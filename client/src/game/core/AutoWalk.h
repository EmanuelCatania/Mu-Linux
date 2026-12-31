#pragma once
// AutoWalk.h — caminar solo hasta una casilla lejana.
//
// DESVIACION 0.97.54: el 0.97k no tiene caminata automática.  Con doble click en
// el mapa (Tab) el héroe va hasta ese punto.  El pathfinder del juego
// (Path_FindRoute) corta la ruta en 15 casillas y explora como mucho 500 nodos,
// así que la ruta completa se calcula una vez sobre todo el mapa y se recorre en
// tramos cortos, cada uno con el mismo envío que un click al piso.  Cualquier
// click al mundo, el joystick o un cambio de mapa la cancelan.

class CAutoWalk {
public:
    // Calcula la ruta hasta (x, y) desde la casilla del héroe y arranca.
    // Devuelve false si el destino no es caminable o no hay camino.
    bool Start(int x, int y);
    // Lo mismo desde un click al piso que Path_FindRoute no alcanza (cámara
    // alejada: más de 15 casillas).  Con el botón mantenido se llama en cada
    // paso: si ya va hacia esa casilla (o una vecina) no recalcula.
    bool StartFromClick(int x, int y);
    // Arrancada por un click al piso: ese mismo click no la cancela.
    bool FromClick() const { return m_Active && m_FromClick; }
    void Cancel() { m_Active = false; m_FromClick = false; }
    bool IsActive() const { return m_Active; }
    int TargetX() const { return m_TargetX; }
    int TargetY() const { return m_TargetY; }
    // Una vez por tick de input, con el héroe vivo.
    void Tick();

private:
    bool BuildPath(int sx, int sy);

    bool m_Active = false;
    bool m_FromClick = false;
    int  m_World = -1;
    int  m_TargetX = 0, m_TargetY = 0;
    int  m_Index = 0;          // casilla de la ruta más cercana al héroe
    unsigned int m_LastSend = 0;   // Ticks() del último 0x10
    int  m_Retries = 0;        // recálculos seguidos sin avanzar
    int  m_Count = 0;
    unsigned char m_PathX[65536], m_PathY[65536];
};

extern CAutoWalk gAutoWalk;
