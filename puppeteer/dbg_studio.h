/* Studio (modellen los bekijken), texturen en beeldlagen voor het debugmenu. */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../../ce/libs/video/rsx_debug_view.h"

namespace studio {
struct Mat { float m[4][4]; };              /* rijen: uit = m * kolom(x,y,z,1) */
Mat maal(const Mat& a, const Mat& b);
bool omkeer(const Mat& a, Mat& uit);

/* Wat er per beeld onderschept wordt; aan/uit vanuit het menu (beelddraad). */
extern bool vang;                            /* alle modellen van dit beeld onthouden en niets tekenen */
extern bool lagen;                           /* de lagen van het beeld bijhouden */
extern int weg_schaduw, weg_licht, weg_nabewerking, weg_decor;   /* onderdelen niet tekenen */
extern uint32_t tekeningen;                  /* aantal tekenopdrachten van het laatste beeld */

int teken(const rsx_dbg_draw* d);            /* haak: 1 = overslaan */
void beeld_klaar();                          /* na elk beeld */
void camera(const Mat& proj, const Mat& view);   /* de camera van het spel */

struct Groep { int van, tot; float mn[3], mx[3], plek[3]; uint32_t driehoeken; std::string naam; };
extern std::vector<Groep> groepen;
void groepeer(bool los);
struct Naam { std::string naam; float p[3]; };
extern std::vector<Naam> namen;

struct Stand { float yaw = 0.35f, pitch = 0.12f, afstand = 1, x = 0, y = 0; int licht = 0, weergave = 0, grond = 0; bool draden = false; };
/* Een model zoals het in de lijst staat: plek, grootte en kenmerken, los van het beeld. */
struct Keuze { float c[3] = {}, r = 1; std::string naam; uint32_t driehoeken = 0; int delen = 0; uint32_t tex = 0; };
Keuze keuze(const Groep& g);
int dichtst(const Keuze& k);                 /* de groep van dit beeld die erbij hoort, of -1 */
/* De spelcamera zo zetten dat het model midden in beeld staat: het spel laat driehoeken weg die van
 * zijn camera af kijken, dus moet die meedraaien. */
void richt(const float* c, float r, const Stand& s, Mat& proj, Mat& view, float& dicht, float& ver);
/* Tekent groep g in het beeld; false als dat (nog) niet kan. */
bool toon(const rsx_draw_backend* be, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt, int g, const Stand& s);
void draden(int g);                          /* draadmodel, via de menulaag */
void verzamel(int g, bool opnieuw);          /* driehoeken van dit beeld onthouden (elke een keer) */
uint32_t verzameld();
std::string bewaar(const std::string& naam, const std::string& map);     /* wat verzameld is: .obj met plaatjes */

struct Laag { uint32_t handle; const char* naam; };
extern Laag laag[4];
bool schrijf_png(const std::string& pad, int w, int h, const uint8_t* rgba);
extern const char* const kLicht[]; extern const int kAantalLicht;
extern const char* const kWeergave[]; extern const int kAantalWeergave;
}
