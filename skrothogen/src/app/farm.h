// Gårdens byggnader och rekvisita, ritade med kod: ladan, boningshuset,
// silon, maskinhallen, balar, gårdsståndet och stolpar. Texturerna (plank,
// tegel, sten, glas med gardiner och annat) räknas fram när spelet startar.
//
// Modellerna läggs in bland miljömodellerna och hämtas med assets::env, till
// exempel assets::env("farm/barn"). Varje modell står på y = 0 med
// framsidan mot +z och mitten i x = z = 0.
#pragma once

namespace farm {

void load();   // efter assets::load (typsnitten behövs för skylten)
void unload(); // före assets::unload

} // namespace farm
