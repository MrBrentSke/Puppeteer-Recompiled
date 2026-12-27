/* Steam (en DS4Windows) maakt van een controller buiten Steam om ook een toetsenbord en muis: kruisje of A drukt dan mee op
 * Enter, een trekker op een muisknop. Het spel kreeg zo kruisje en Start tegelijk: het poppetje sprong en het pauzemenu ging open.
 * Een toets die samen met een knop van de controller komt telt daarom niet mee, tot hij weer los is. Zolang er geen
 * controller gebruikt wordt, komt elke toets meteen door. */
#pragma once
#include <cstdint>
struct PadEcho {
    static constexpr double SAMEN = 0.08, WACHT = 0.06, PAS_NOG = 30;   /* seconden */
    struct { bool neer, weg, zeker; double t, tot; } r[256] = {};
    uint16_t was = 0; bool trok = false, trekt = false; double druk = -1000, gebruikt = -1000;
    void pad(uint16_t knoppen, int l2, int r2, double t)
    {
        trekt = l2 > 8 || r2 > 8;
        if ((knoppen & ~was) || (trekt && !trok)) druk = t;
        if (knoppen || trekt) gebruikt = t;
        was = knoppen; trok = trekt;
    }
    bool toets(int vk, bool neer, double t)
    {
        auto& k = r[vk & 255];
        if (!neer) { if (k.neer && !k.zeker && !k.weg && t - druk > SAMEN) k.tot = t + 0.05; k.neer = false; return t < k.tot; }   /* heel kort getikt: toch nog even doorgeven */
        if (!k.neer) { k.neer = true; k.weg = false; k.t = t; k.zeker = t - gebruikt > PAS_NOG; }
        if (k.zeker) return true; if (k.weg) return false;
        const double d = druk - k.t; if ((d > -SAMEN && d < SAMEN) || (trekt && vk < 7)) { k.weg = true; return false; }
        if (t - k.t >= WACHT) k.zeker = true; return k.zeker;
    }
};
