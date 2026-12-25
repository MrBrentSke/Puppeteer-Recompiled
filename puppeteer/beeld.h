/* beeld.h -- beeldkwaliteit: randverzachting op de videokaart (in plaats van de MLAA op de SPU's),
 * tekenresolutie en tussenbeelden (60 beelden/s op het scherm terwijl het spel op 30 blijft rekenen). */
#pragma once
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include "../../ce/libs/video/rsx_draw_engine.h"
namespace beeld {
enum Aa { AA_SPU = 0, AA_KAART = 1, AA_UIT = 2 };
extern volatile int aa;
extern volatile int fps;            /* 30 of 60 */
extern volatile int tussen_actief;
void instellingen();              /* uit de omgeving: RESOLUTIE, BEELDEN, RANDEN, RSX_DISPLAY */
const char* maat_tekst(); void maat_stap(int d);
bool volledig(); void volledig_wissel(); void fps_wissel(); void aa_stap(int d);
void texturen_wissel(); void licht_veranderd();
void ini_schrijf(const std::vector<std::pair<std::string, std::string>>& regels);   /* NAAM=WAARDE in Puppeteer.ini */
void bewaar();                    /* wijzigingen naar Puppeteer.ini */
void voor_tonen(const rsx_draw_backend* be, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt);
}
