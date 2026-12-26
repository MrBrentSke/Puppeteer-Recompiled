/* De instelbare waarden van het spel: groep, naam, plek van het object (de waarde staat op +0x3C).
 * De lijst zelf komt uit het spel en wordt gemaakt door builder/params.py. */
#pragma once
#include <stdint.h>
struct DbgWaarde { const char* groep; const char* naam; uint32_t ea; };
extern const DbgWaarde kWaarden[]; extern const int kWaardenN;
