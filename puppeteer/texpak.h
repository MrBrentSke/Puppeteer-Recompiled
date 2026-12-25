/* texpak.h -- scherpere of eigen texturen in plaats van die van het spel.
 * texturen-hd.pak (naast Puppeteer.exe) en losse PNG's in texturen-eigen\ (de sleutel staat in de bestandsnaam). */
#pragma once
#include <stdint.h>
namespace texpak {
extern volatile bool aan;
void begin();                    /* na het lezen van de instellingen */
void beeld();                    /* een keer per beeld */
void zet(bool a);
int aantal(); int eigen(); int in_gebruik();
bool sleutel(uint32_t fmt, uint32_t w, uint32_t h, const uint8_t* d, uint64_t& k);   /* false: deze soort wordt niet vervangen */
}
