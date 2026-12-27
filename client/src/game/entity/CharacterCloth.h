#pragma once

// Se invoca una vez por paso, después de preparar la pose autoritativa.
struct CHARACTER;
void CharacterCloth_Tick(CHARACTER* entity);

// 0.99: dibuja las telas del Dark Lord (el pelo y, si la lleva, la Capa del Lord).
void DarkLordCloth_Render(CHARACTER* entity);
