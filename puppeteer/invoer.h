/* Toetsenbord, muis en controllerknoppen: zelf te kiezen, bewaard in Puppeteer.ini. */
#pragma once
#include <cstdint>
#include <string>
namespace invoer {
void start();
/* --- voor het menu (beelddraad) --- */
constexpr int ACTIES = 21, KNOPPEN = 12;
extern volatile int muis_aan, muis_snel, indeling;      /* indeling: 0 muis en toetsenbord, 1 klassiek, 2 eigen */
const char* actie_naam(int a);  std::string actie_toetsen(int a);
const char* knop_naam(int k);   std::string knop_waarde(int k);
void vang_toets(int a);         /* de volgende toets of muisknop hoort bij deze actie */
void vang_knop(int k);          /* de volgende controllerknop */
bool vangt(); bool vangt_knop(); std::string vang_tekst(); void vang_stop();
void muis_wissel(); void muis_stap(int d); void indeling_stap(int d); void alles_terug();
void bewaar();
/* de aanwijzer, in 1280x720; 0 = niet tonen, 1 = helemaal */
float wijzer(float& x, float& y);
/* de gewone muisaanwijzer in een menu (1280x720): false = niet in het venster; bewoog = sinds de vorige vraag */
bool menu_muis(float& x, float& y, bool& bewoog, int wie);
void menu_begin(int wie);                               /* waar de aanwijzer nu staat telt nog niet als bewegen */
bool klik();                                            /* is er in een menu geklikt? (een keer waar) */
/* --- komt van debugmode.cpp --- */
struct Stand { bool level, menu; };                     /* loopt er een level; staat er een menu open */
Stand stand();
bool vriendje(float& x, float& y, float& eenheid);      /* plek op het scherm (1280x720), beeldpunten per spelmeter */
}
