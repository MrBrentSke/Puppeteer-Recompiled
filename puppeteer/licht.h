/* licht.h -- "theaterlicht": extra belichting uit de lagen van het spel zelf (diepte, richting, glans en elke lamp). */
#pragma once
#include <cstdint>
#include "../../ce/libs/video/rsx_debug_view.h"
namespace licht {
extern volatile int stand;                       /* 0 uit, 1 mooi, 2 ultra */
extern volatile int level;                       /* loopt er een level? in de menu's blijft alles zoals het was */
void start();
void vooraf(const rsx_draw_backend* B, uint32_t fmt);   /* maakt de shaders alvast, op de achtergrond */
void teken(const rsx_dbg_draw* d);               /* bij elke tekening: de lampen onthouden */
void lens(float tx, float ty);                   /* halve kijkhoek van de camera (tangens) */
uint32_t doe(const rsx_draw_backend* B, uint32_t surf, uint32_t w, uint32_t h, uint32_t fmt);   /* geeft het nieuwe beeld, of surf */
}
namespace beeld {      /* uit beeld.cpp */
uint32_t maak_pijp(const rsx_draw_backend* B, const char* ps, uint32_t fmt);
void doe_stap(const rsx_draw_backend* B, uint32_t doel, uint32_t w, uint32_t h, uint32_t pijplijn, const uint32_t* tex, int n, const float* cst, uint32_t cst_n);
}
