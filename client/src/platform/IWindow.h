#pragma once
#include <cstdint>

namespace Platform {
struct WindowSettings {
    uint32_t width;
    uint32_t height;
    bool windowMode;
    bool borderless;
    // false: ventana sin contexto OpenGL (el render la toma por su cuenta, p. ej. WebGPU).
    bool openGL = true;
    // Muestras de MSAA del framebuffer OpenGL (0 sin MSAA).
    int samples = 0;
};

// Ventana y modo de video. Input, bombeo de eventos y contexto GL se extraen aparte.
class IWindow {
public:
    virtual ~IWindow() = default;
    virtual void ServiceLoadingEvents(unsigned maximum) = 0;
    virtual void ServiceEvents() {}
    virtual bool UsesPlatformPump() const { return false; }
    virtual bool CloseRequested() const { return false; }
    virtual void Shutdown() {}
    // Si la ventana es la que está adelante, con el teclado.
    virtual bool HasFocus() const { return true; }
    virtual void ShowError(const char* text, const char* title, bool attach, bool errorIcon) = 0;
    virtual bool Create(const WindowSettings& settings) = 0;
    virtual bool IsCreated() const = 0;
    virtual void ChangeMode(const WindowSettings& settings) = 0;
    // Si el monitor de la ventana tiene esa resolución como modo de pantalla.
    // Sin ventana o sin datos del monitor, todas valen.
    virtual bool SupportsResolution(uint32_t width, uint32_t height) const { (void)width; (void)height; return true; }
    virtual void RestoreDisplay() = 0;
    virtual void SetTitle(const char* title) = 0;
    virtual void ShowAndFocus() = 0;
    virtual void QuitLoop() = 0;
    virtual void CloseWindow() = 0;
    virtual void RequestCloseApplication() = 0;
    // El juego avisa si hay un campo de texto con foco (login, chat).  En la
    // Steam Deck abre y cierra el teclado en pantalla de Steam.
    virtual void SetTextFieldActive(bool) {}
};
IWindow& GetWindow();
} // namespace Platform
