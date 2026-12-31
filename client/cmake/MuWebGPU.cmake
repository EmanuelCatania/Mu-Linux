# Backend de render WebGPU (Fase 4): Dawn enlazado estático, sin DLL propias.
#
# Dawn llega por vcpkg (vcpkg.json, feature "webgpu"); los presets de Windows
# x64, Linux y macOS (macos-webgpu-release, Metal) configuran el toolchain, el
# triplet (cmake/triplets/*-mu) y la feature. Sólo 64 bits: el build de 32 bits
# de Dawn falla dentro de Dawn (D3D12 en cada cuadro, D3D11 al cerrar) y no se
# mantiene.
option(MU_RENDER_WEBGPU "Compilar el backend de render WebGPU (Dawn vía vcpkg)" OFF)
if(NOT MU_RENDER_WEBGPU)
    return()
endif()
if(EMSCRIPTEN)
    # Navegador: el webgpu.h de Dawn para Emscripten (emdawnwebgpu) llega como
    # port de emsdk; no hay Dawn nativo ni vcpkg.  wasm32 es de 32 bits a
    # propósito, el chequeo de abajo es para Dawn nativo.
    add_library(dawn::webgpu_dawn INTERFACE IMPORTED)
    set_target_properties(dawn::webgpu_dawn PROPERTIES
        INTERFACE_COMPILE_OPTIONS "--use-port=emdawnwebgpu"
        INTERFACE_LINK_OPTIONS "--use-port=emdawnwebgpu")
    return()
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "WebGPU sólo se soporta en 64 bits")
endif()
if(MINGW AND _VCPKG_INSTALLED_DIR AND VCPKG_TARGET_TRIPLET)
    # MinGW (preset mingw-x64-webgpu-release): la toolchain busca paquetes sólo
    # bajo CMAKE_FIND_ROOT_PATH, y en el primer configure, el que instala Dawn,
    # vcpkg todavía no dejó ahí su carpeta.
    list(APPEND CMAKE_FIND_ROOT_PATH "${_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
endif()
find_package(Dawn CONFIG REQUIRED)
if(WIN32 AND VCPKG_APPLOCAL_DEPS)
    # La feature d3d12 instala dxcompiler.dll/dxil.dll como dependencia aunque
    # Dawn no los use (el triplet desactiva DXC): que no se copien al exe.
    message(FATAL_ERROR "Configurar con -DVCPKG_APPLOCAL_DEPS=OFF (lo fijan los presets)")
endif()
