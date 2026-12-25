/* Taal van het debugmenu: de teksten staan in het Nederlands in de code; deze lijst geeft het Engels.
 * Wat niet in de lijst staat (namen uit het spel, getallen) blijft zoals het is. */
#pragma once
#include <string>
namespace taal {
extern volatile int engels;                       /* 1 = Engels (gewoon), 0 = Nederlands */
void begin();                                     /* TAAL=en of nl uit Puppeteer.ini */
void wissel();                                    /* omzetten en onthouden */
const char* f(const char* nl);                    /* vaste tekst of printf-vorm */
std::string t(const std::string& nl);
}
