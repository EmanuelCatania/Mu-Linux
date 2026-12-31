#pragma once
// Se incluye después de stdafx.h (DWORD).

// La página que contiene al cliente web.  En el navegador no hay resoluciones
// fijas: la ventana del juego es el espacio que deja la página, y cambia cuando
// el jugador redimensiona el navegador o entra a pantalla completa.
namespace WebPage {
#ifdef __EMSCRIPTEN__
// Tamaño disponible en la página, en píxeles CSS (con un mínimo jugable).
void Size(DWORD& width, DWORD& height);
// Una vez por frame: si la página cambió de tamaño (y se quedó quieta un
// momento), la ventana del juego pasa a ese tamaño.
void Tick();
// Le devuelve el control al navegador hasta su próximo cuadro (refresco del
// monitor), así presenta lo dibujado y atiende eventos y red.
void WaitFrame();
constexpr bool IsWeb() { return true; }
// La página detectó pantalla táctil al cargar (argumento --mobile).
bool DetectedTouch();
// Interfaz táctil activa: la opción de controles (ControlMode) en táctil, o en
// automático con pantalla táctil detectada.
bool IsTouch();
// La página eligió WebGL 2 (argumento --webgl2): el navegador no tiene WebGPU, o
// la dirección lleva ?render=webgl2.
bool UseWebGL2();
// Vuelve a cargar la página para dibujar con WebGL 2 sólo esa vez.
void RestartWithWebGL2();
// Aviso fijo de la página: WebGL 2 no arrancó.
void ShowWebGL2Failed();
// Pantalla completa de la página.  Pedirla necesita un click reciente del
// jugador: se llama desde el click en Opciones, que lo es.
bool IsFullscreen();
void SetFullscreen(bool on);
// El juego terminó (Salir del juego): la página guarda lo pendiente y vuelve
// al inicio del sitio.
void Exited();
#else
constexpr bool IsWeb() { return false; }
inline bool DetectedTouch() { return false; }
inline bool IsTouch() { return false; }
#endif
}
