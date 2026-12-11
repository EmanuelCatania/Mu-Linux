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
    void Cancel() { m_Active = false; }
    bool IsActive() const { return m_Active; }
    int TargetX() const { return m_TargetX; }
    int TargetY() const { return m_TargetY; }
    // Una vez por tick de input, con el héroe vivo.
    void Tick();

private:
    bool BuildPath(int sx, int sy);

    bool m_Active = false;
    int  m_World = -1;
    int  m_TargetX = 0, m_TargetY = 0;
    int  m_Index = 0;          // casilla de la ruta más cercana al héroe
    int  m_Wait = 0;           // ticks hasta el próximo envío
    int  m_Retries = 0;        // recálculos seguidos sin avanzar
    int  m_Count = 0;
    unsigned char m_PathX[65536], m_PathY[65536];
};

extern CAutoWalk gAutoWalk;
