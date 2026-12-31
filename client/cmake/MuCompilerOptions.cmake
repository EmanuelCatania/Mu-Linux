# Sólo existen Debug y Release, como en el .sln.
set(CMAKE_CONFIGURATION_TYPES Debug Release CACHE STRING "" FORCE)

# Conservar los flags inicializados por el toolchain (especialmente -m32).
# El ejecutable Linux sigue en integración; sus presets públicos son platform-only.
if(EMSCRIPTEN)
    # -msse2 + -msimd128: los intrínsecos SSE del cliente se traducen a SIMD de
    # wasm.  Los hilos (texturas, prefetch, transformaciones) van con pthreads,
    # que en el navegador piden aislamiento de origen (COOP/COEP).  clang trata
    # como error los estrechamientos DWORD->int que GCC y MSVC sólo avisan.
    set(MU_COMMON_COMPILE_OPTIONS -fsigned-char -msimd128 -msse2 -pthread -Wno-c++11-narrowing)
    return()
endif()
if(NOT MSVC)
    # -msse2 sólo existe en x86. En ARM (Apple Silicon, linux-arm64) clang
    # rechaza el flag; stb_image cae en la ruta escalar sin STBI_SSE2.
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i.86|x86")
        set(MU_COMMON_COMPILE_OPTIONS -fsigned-char -mfpmath=sse -msse2)
    else()
        set(MU_COMMON_COMPILE_OPTIONS -fsigned-char)
        if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
            # apple-m1 cubre toda la familia M1–M4 con NEON/FP completos y
            # conserva portabilidad en binarios distribuidos. Con
            # -DMU_MACOS_NATIVE_CPU=ON se compila para el CPU local (-mcpu=native).
            option(MU_MACOS_NATIVE_CPU "Optimizar para el CPU Apple Silicon local (-mcpu=native)" OFF)
            if(MU_MACOS_NATIVE_CPU)
                set(_mu_apple_cpu -mcpu=native)
            else()
                set(_mu_apple_cpu -mcpu=apple-m1)
            endif()
            list(APPEND MU_COMMON_COMPILE_OPTIONS
                ${_mu_apple_cpu}
                -fomit-frame-pointer
                -fno-math-errno
                -fno-trapping-math)
        endif()
    endif()
    return()
endif()

# Se vacían los flags por defecto de CMake (/RTC1, /Ob0, /Ob2, /DNDEBUG, /W1...,
# y -DWIN32/-D_DEBUG de rc.exe) para que sólo queden los que pone cada target,
# igual que en el .vcxproj.
foreach(lang C CXX RC)
    set(CMAKE_${lang}_FLAGS "")
    set(CMAKE_${lang}_FLAGS_DEBUG "")
    set(CMAKE_${lang}_FLAGS_RELEASE "")
endforeach()
foreach(kind EXE STATIC SHARED MODULE)
    set(CMAKE_${kind}_LINKER_FLAGS "")
    set(CMAKE_${kind}_LINKER_FLAGS_DEBUG "")
    set(CMAKE_${kind}_LINKER_FLAGS_RELEASE "")
endforeach()

# Opciones de compilación del cliente mu97k, equivalentes a los defaults
# de v143 que el .vcxproj no pisa (msbuild las pasa explícitas a cl):
#   /EHsc  ExceptionHandling=Sync          /FC  UseFullPaths (afecta a __FILE__)
#   /Gd /Gm- /GS /Zc:forScope /Zc:inline /Zc:wchar_t   defaults de v143
#   /JMC   SupportJustMyCode (Debug)       /Od  Optimization=Disabled (Debug)
#   /O2 /Oi /Gy /GL  MaxSpeed + IntrinsicFunctions + FunctionLevelLinking +
#                    WholeProgramOptimization (Release)
set(MU_COMMON_COMPILE_OPTIONS
    /EHsc
    /FC
    /Gd
    /Gm-
    /GS
    /Zc:forScope
    /Zc:inline
    /Zc:wchar_t
    $<$<CONFIG:Debug>:/JMC>
    $<$<CONFIG:Debug>:/Od>
    $<$<CONFIG:Release>:/O2>
    $<$<CONFIG:Release>:/Oi>
    $<$<CONFIG:Release>:/Gy>
    $<$<CONFIG:Release>:/GL>
)

# Runtime de C++ estático (/MT, /MTd en Debug): el exe no depende del
# redistributable de Visual C++. Las dependencias que se compilan acá (SDL3,
# FreeType, HarfBuzz...) y las de vcpkg (triplets cmake/triplets/*-mu) usan el
# mismo runtime; mezclarlo con /MD no enlaza.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Debug -> /ZI (EditAndContinue, default de v143 en Debug); Release -> /Zi.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
    "$<IF:$<CONFIG:Debug>,EditAndContinue,ProgramDatabase>")

