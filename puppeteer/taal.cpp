#include "taal.h"
#include "beeld.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <unordered_map>
namespace taal {
volatile int engels = 1;
static const char* const L[][2] = {
    /* hoofdmenu */
    { "Beeldkwaliteit", "Graphics" }, { "Resolutie, 60 beelden per seconde, volledig scherm", "Resolution, 60 frames per second, full screen" },
    { "Besturing", "Controls" }, { "Muis, toetsen en controllerknoppen zelf kiezen", "Set up your mouse, keys and controller buttons" },
    { "Onsterfelijk, krachten, snelheid, springen", "Invincibility, powers, speed, jumping" },
    { "Hoofden", "Heads" }, { "Zet een van de 100 hoofden op", "Put on any of the 100 heads" },
    { "Tijd", "Time" }, { "Stilzetten, slow motion, beeld voor beeld", "Freeze, slow motion, frame by frame" },
    { "Vrije camera", "Free camera" }, { "Vlieg zelf door het toneel", "Fly around the stage" },
    { "Bekijk elk model los, met eigen lampen", "View every model on its own, with custom lights" },
    { "Alle texturen die nu geladen zijn", "Every texture that is loaded right now" },
    { "Beeldlagen en weergave", "Render layers and display" }, { "Hoe het beeld is opgebouwd; HUD aan en uit", "How the picture is built up; HUD on and off" },
    { "Spullen maken", "Spawn items" }, { "Voorwerpen in het level zetten", "Drop items into the level" },
    { "Naar de volgende sc\xC3\xA8ne springen", "Jump to the next scene" },
    { "Alle spelwaarden", "All game values" }, { "%d waarden van de makers, live aan te passen", "%d developer values you can change live" },
    { "Eigen script", "Custom script" }, { "Voer je eigen Lua-script uit", "Run your own Lua script" },
    { "Info op het scherm", "On-screen info" }, { "Beelden per seconde, plek, sc\xC3\xA8ne", "Frames per second, position, scene" },
    { "Spel afsluiten", "Quit game" }, { "Zeker? Druk nog een keer", "Are you sure? Press again" }, { "Wat je na het laatste opslagpunt deed, ben je kwijt", "Anything after the last save point will be lost" },
    /* beeldkwaliteit */
    { "Resolutie", "Resolution" }, { "Hoger is scherper en vraagt meer van je videokaart", "Higher is sharper and works your GPU harder" },
    { "Beelden per seconde", "Frames per second" }, { "Nu niet actief: het spel haalt er even te weinig", "Not active now: the game is running too slowly" },
    { "Bij 60 maakt je videokaart er beelden tussen; het spel blijft even snel", "At 60 your GPU adds in-between frames; game speed stays the same" },
    { "Volledig scherm", "Full screen" }, { "Gladde randen", "Anti-aliasing" }, { "processor (PS3)", "CPU (PS3)" }, { "uit", "off" }, { "videokaart", "GPU" },
    { "Videokaart is het snelst en werkt op elke resolutie", "GPU is fastest and works at any resolution" },
    { "Texturen", "Textures" }, { "%d scherpere en %d eigen texturen, nu %d in gebruik", "%d sharper and %d custom textures, %d in use now" },
    { "Wordt onthouden in Puppeteer.ini", "Saved in Puppeteer.ini" },
    { "Theaterlicht", "Theatre lighting" }, { "mooi", "nice" },
    { "Lichtbundels, zachte schaduwen, weerkaatsing en gloed; vraagt videokaart", "Light beams, soft shadows, bounce light and glow; needs GPU power" }, { "Werkt niet samen met gladde randen op de processor", "Does not work with anti-aliasing on the CPU" },
    /* besturing */
    { "Muis gebruiken", "Use mouse" }, { "Het vriendje vliegt naar waar je wijst", "Your companion flies to where you point" },
    { "Snelheid van de muis", "Mouse speed" }, { "Indeling", "Layout" }, { "eigen", "custom" }, { "klassiek", "classic" }, { "muis en toetsen", "mouse and keys" },
    { "Klassiek: de toetsen van voor de muisbesturing", "Classic: the keys from before mouse support" },
    { "Toetsen en muisknoppen", "Keys and mouse buttons" }, { "Kies zelf welke toets wat doet", "Choose what each key does" },
    { "Controllerknoppen", "Controller buttons" }, { "Kies zelf welke knop wat doet", "Choose what each button does" },
    { "Alles terug naar normaal", "Reset everything" }, { "Besturing staat weer normaal", "Controls are back to normal" },
    { "Toetsen en muis", "Keys and mouse" }, { "Kies deze regel en druk dan op de nieuwe toets", "Select this line, then press the new key" },
    { "Kies deze regel en druk dan op de nieuwe knop", "Select this line, then press the new button" },
    { "Druk op een knop van je controller", "Press a button on your controller" }, { "Druk op een toets, muisknop of draai aan het wiel", "Press a key or mouse button, or turn the wheel" },
    { "Escape: laten zoals het was", "Escape: leave it as it was" }, { "geen", "none" }, { "  of  ", "  or  " },
    { "Lopen naar links", "Move left" }, { "Lopen naar rechts", "Move right" }, { "Omhoog", "Up" }, { "Bukken", "Crouch" },
    { "Springen (kruisje)", "Jump (Cross)" }, { "Knippen (vierkantje)", "Cut (Square)" }, { "Onderzoeken (R2)", "Investigate (R2)" }, { "Rollen (L2)", "Roll (L2)" },
    { "Driehoekje", "Triangle" }, { "Rondje", "Circle" }, { "Vorig hoofd", "Previous head" }, { "Volgend hoofd", "Next head" }, { "Kracht van het hoofd", "Head power" },
    { "Vriendje naar links", "Companion left" }, { "Vriendje naar rechts", "Companion right" }, { "Vriendje omhoog", "Companion up" }, { "Vriendje omlaag", "Companion down" },
    { "Pauze, filmpje overslaan (Start)", "Pause, skip cutscene (Start)" }, { "Pauze (Start)", "Pause (Start)" },
    { "Rechterstick indrukken", "Press right stick" }, { "Linkerstick indrukken", "Press left stick" },
    { "Kruisje / A", "Cross / A" }, { "Vierkantje / X", "Square / X" }, { "Driehoekje / Y", "Triangle / Y" }, { "Rondje / B", "Circle / B" },
    { "Muis links", "Left mouse" }, { "Muis rechts", "Right mouse" }, { "Muis midden", "Middle mouse" }, { "Muis duim 1", "Mouse thumb 1" }, { "Muis duim 2", "Mouse thumb 2" },
    { "Muiswiel op", "Wheel up" }, { "Muiswiel neer", "Wheel down" }, { "Shift links", "Left Shift" }, { "Shift rechts", "Right Shift" }, { "Ctrl links", "Left Ctrl" }, { "Ctrl rechts", "Right Ctrl" },
    { "Alt links", "Left Alt" }, { "Alt rechts", "Right Alt" }, { "Spatie", "Space" }, { "Pijl links", "Left arrow" }, { "Pijl omhoog", "Up arrow" }, { "Pijl rechts", "Right arrow" }, { "Pijl omlaag", "Down arrow" },
    { "Toets ", "Key " },
    /* kutaro en hoofden */
    { "Onsterfelijk", "Invincible" }, { "Vijanden raken je niet meer; vallen kost nog wel een hoofd", "Enemies can't hurt you; falling still costs a head" },
    { "Altijd drie hoofden", "Always three heads" }, { "Vult je hoofden steeds weer aan", "Keeps refilling your heads" },
    { "Vliegen met de rechterstick", "Fly with the right stick" }, { "Zet Kutaro overal neer, ook in de lucht", "Put Kutaro anywhere, even in mid-air" },
    { "Krachten", "Powers" }, { "Schild van de ridder", "Knight's shield" }, { "Bommen van de ninja", "Ninja's bombs" }, { "Haak van de piraat", "Pirate's hook" }, { "Kracht van de worstelaar", "Wrestler's strength" },
    { "Kracht gekregen", "Power unlocked" }, { "Kracht weg", "Power removed" }, { "Bewegen", "Movement" },
    { "Loopsnelheid", "Walking speed" }, { "Kruisje = terug naar normaal", "Cross = back to normal" }, { "Snelheid in de lucht", "Air speed" },
    { "Zwaartekracht bij springen", "Jump gravity" }, { "Lager = hoger en langer springen", "Lower = higher and longer jumps" },
    { "Loopsnelheid zonder hoofd", "Walking speed without a head" }, { "Snelheid van de knipschaar", "Scissors speed" }, { "Terug naar normaal", "Back to normal" },
    { "Hoofd", "Head" }, { "%d van 99", "%d of 99" }, { "Hoofd %d", "Head %d" }, { "Links en rechts om te kiezen, kruisje om op te zetten", "Left and right to choose, Cross to put it on" },
    { "Volgende hoofd meteen opzetten", "Put on the next head" }, { "Verras me", "Surprise me" }, { "Vaste krachten", "Always on" },
    /* tijd en camera */
    { "Spel stilzetten", "Freeze game" }, { "Het beeld blijft lopen, het spel staat stil", "The picture keeps running, the game stands still" },
    { "E\xC3\xA9n beeld verder", "One frame forward" }, { "Handig om een beweging uit te pluizen", "Handy for studying an animation" }, { "Tien beelden verder", "Ten frames forward" },
    { "%d keer trager", "%d times slower" }, { "Versnellen", "Fast forward" }, { "%d keer sneller", "%d times faster" }, { "Kost rekenkracht", "Takes extra processing power" },
    { "Stilzetten als dit menu open is", "Freeze while this menu is open" },
    { "Linkerstick vliegen, rechterstick kijken, L2 en R2 omlaag en omhoog", "Left stick flies, right stick looks, L2 and R2 down and up" },
    { "Snelheid", "Speed" }, { "%.0f graden", "%.0f degrees" }, { "Camera terug op zijn plek", "Reset the camera" }, { "Camera staat weer goed", "Camera is back in place" },
    { "Driehoekje verbergt dit menu", "Triangle hides this menu" },
    /* weergave en beeldlagen */
    { "Weergave", "Display" }, { "HUD tonen", "Show HUD" }, { "HUD aan", "HUD on" }, { "HUD uit", "HUD off" },
    { "Beeldlagen bekijken", "View render layers" }, { "Kleur, reli\xC3\xAB" "f, beweging, los van het licht", "Color, relief and motion, without the lighting" },
    { "Schaduwen", "Shadows" }, { "Lampen", "Lights" }, { "Gloed", "Glow" },
    { "Kleur zonder licht", "Color without lighting" }, { "Reli\xC3\xAB" "f (normals)", "Relief (normals)" }, { "Beweging en glans", "Motion and gloss" }, { "Basislicht", "Base lighting" },
    { "andere laag", "other layer" }, { "tekst verbergen", "hide text" },
    /* spullen, levels, waarden, script */
    { "Maansterren bij Kutaro", "Moonsparkles near Kutaro" }, { "Zeven maansterren", "Seven Moonsparkles" }, { "Grote maanster bij Kutaro", "Big Moonsparkle near Kutaro" }, { "Grote maanster", "Big Moonsparkle" },
    { "Aardbeving", "Earthquake" }, { "Boem!", "Boom!" }, { "Nu", "Now" }, { "Volgende sc\xC3\xA8ne", "Next scene" }, { "Volgende sc\xC3\xA8ne...", "Next scene..." }, { "Kan een stuk van het verhaal overslaan", "May skip part of the story" },
    { "%d veranderd", "%d changed" }, { "Links en rechts: aanpassen. L1 en R1: grote stappen. Kruisje: terug naar normaal", "Left and right: adjust. L1 and R1: big steps. Cross: reset" },
    { "Zet een bestand scrap.lua naast Puppeteer.exe.", "Put a file scrap.lua next to Puppeteer.exe." }, { "scrap.lua uitvoeren", "Run scrap.lua" }, { "Geen scrap.lua gevonden", "No scrap.lua found" }, { "Script klaar", "Script finished" }, { "Antwoord", "Answer" },
    { "er loopt nu geen level", "no level is running" }, { "script te lang", "script too long" },
    /* knoppen onderaan */
    { "kiezen", "select" }, { "terug", "back" }, { "verbergen", "hide" }, { "sluiten", "close" }, { "Links rechts", "Left Right" },
    { "draaien, zoomen", "rotate, zoom" }, { "licht", "light" }, { "weergave", "shading" }, { "achtergrond", "background" }, { "opslaan", "save" },
    { "vorige, volgende", "previous, next" }, { "zoomen, schuiven", "zoom, move" }, { "kanaal", "channel" }, { "opslaan als PNG", "save as PNG" }, { "groot bekijken", "view large" }, { "kleine verbergen", "hide small ones" }, { "ook hele kleine", "show tiny ones" }, { "bladzijde", "page" },
    /* studio en texturen */
    { "Opslaan is niet gelukt", "Saving failed" }, { "Opgeslagen in %s (%u driehoeken)", "Saved in %s (%u triangles)" }, { "Van alle kanten opnemen... %d%%", "Capturing from all sides... %d%%" },
    { "Modellen zoeken...", "Looking for models..." }, { "Model %d", "Model %d" }, { "%d van %d", "%d of %d" }, { "%u driehoeken in beeld, %d onderdelen", "%u triangles on screen, %d parts" },
    { "Licht: ", "Light: " }, { "Weergave: ", "Shading: " }, { "Losse onderdelen", "Separate parts" }, { "Hele modellen", "Whole models" }, { "Spel staat stil", "Game is frozen" },
    { "D-pad omhoog: draadmodel.  D-pad omlaag: los of heel.  L2: beweging aan of uit.  R2: beginstand.  Start: menu verbergen", "D-pad up: wireframe.  D-pad down: parts or whole.  L2: animation on or off.  R2: reset view.  Start: hide menu" },
    { "Warm toneel", "Warm stage" }, { "Maanlicht", "Moonlight" }, { "Van voren", "From the front" }, { "Tegenlicht", "Backlight" }, { "Met licht", "Lit" }, { "Alleen kleur", "Color only" }, { "Glans", "Gloss" },
    { "Kleur met doorzichtigheid", "Color with transparency" }, { "Kleur", "Color" }, { "Rood", "Red" }, { "Groen", "Green" }, { "Blauw", "Blue" }, { "grijs", "gray" }, { "soort %02X", "type %02X" },
    { "Geen texturen geladen", "No textures loaded" }, { "%d van %d, %s", "%d of %d, %s" }, { "%d texturen, %s", "%d textures, %s" }, { "Opgeslagen als ", "Saved as " }, { "Deze soort kan ik niet opslaan", "This type can't be saved" },
    { "%.0f beelden per seconde, %u tekeningen", "%.0f frames per second, %u draw calls" },
};
const char* f(const char* nl)
{
    if (!engels) return nl;
    static const auto* m = [] { auto* p = new std::unordered_map<std::string_view, const char*>; for (auto& r : L) (*p)[r[0]] = r[1]; return p; }();
    const auto i = m->find(nl); return i == m->end() ? nl : i->second;
}
std::string t(const std::string& nl) { return f(nl.c_str()); }
void begin() { const char* e = getenv("TAAL"); engels = !(e && (*e == 'n' || *e == 'N')); }
void wissel() { engels = !engels; beeld::ini_schrijf({ { "TAAL", engels ? "en" : "nl" } }); }
}
