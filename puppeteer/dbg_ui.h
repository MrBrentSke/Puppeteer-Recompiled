/* Tekenlaag van het debugmenu: vlakken, tekst en plaatjes over het beeld, via de beeldmotor zelf
 * (werkt dus zowel met Vulkan als Direct3D 12). Alles in 1280x720. */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../../ce/libs/video/rsx_debug_view.h"

namespace ui {
struct Kleur { float r, g, b, a; };
inline Kleur kl(uint32_t rgb, float a = 1.0f) { return { ((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, a }; }
enum Font { F_TITEL, F_KOP, F_TEKST, F_VET, F_KLEIN, F_AANTAL };
enum Lijn { LINKS, MIDDEN, RECHTS };
enum Kanaal { K_ALLES, K_RGB, K_ROOD, K_GROEN, K_BLAUW, K_ALPHA };
enum Icoon { I_KRUIS, I_ROND, I_VIERKANT, I_DRIEHOEK, I_AANTAL };

bool begin(const rsx_draw_backend* be, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt);
void vlak(float x, float y, float w, float h, Kleur k);
void verloop(float x, float y, float w, float h, Kleur links, Kleur rechts);
void rond(float x, float y, float w, float h, float straal, Kleur k);
void rand(float x, float y, float w, float h, float dik, Kleur k);
void vermenig(float x, float y, float w, float h, Kleur k);      /* zachte vlek die het beeld inkleurt */
float tekst(Font f, float x, float y, const std::string& s, Kleur k, Lijn l = LINKS, float schaal = 1.0f);
float breed(Font f, const std::string& s, float schaal = 1.0f);
void icoon(Icoon i, float x, float y, float maat, Kleur k);
void plaatje(uint32_t handle, float x, float y, float w, float h, Kanaal k, Kleur tint, bool scherp = false, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
void lijn(float x0, float y0, float x1, float y1, float dik, Kleur k);
void klem(float x, float y, float w, float h);                   /* knipgebied; w = 0: alles */
void eind();
}
