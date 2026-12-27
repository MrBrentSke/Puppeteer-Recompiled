# Puppeteer pc-port - stand op 24 december 2026 (elfde versie)

Spel: BCES00935 v01.00 (Europa). SHA-256 van EBOOT.elf: 97c16981a0f5e123c10e424bbea3c1b301adcba0c649008e3685e9270287b4bf
Toolkit: dysasm/ps3recomp-ce, commit 7cd6f8a, met patches/ps3recomp-ce-puppeteer.patch (git apply).
Dit pakket bevat geen spelcode en geen spelbestanden.

## Vijftiende versie (testversie 13)
- Pauzemenu met vijf regels (level al uitgespeeld): regels staan op 294 + 59n; de gekozen regel van het spel bleef wit naast Debug Mode.
- Muis in het pauzemenu en in Debug Mode: aanwijzen en klikken (menu_muis, klik; in het pauzemenu loopt pad_filter zelf naar de regel).

## Veertiende versie (testversie 12)
- Rekenblok EA 0x6FBB80 (0x910 bytes, LS 0x5980) dat SPU-taak spu_0008 (img 9) zelf inlaadt: liep 64 keer per beeld door de vertolker
  (540.000 stappen) in a23, a31-a33, a43, a52, a53, a7x. Omgezet met zetkern.py (--reloc, img 211). 17 ms -> 0,5 ms per keer, byte voor
  byte gelijk (PUPPETEER_KERNPROEF=<bestand van SPU_ENTRY_DUMP>). a52_HM2 op 2 kernen: 1,0 -> 7 beelden/s. PUPPETEER_KERN_INTERP=1 = oud.
- puppeteer/invoer.cpp: toetsenbord, muis en controllerknoppen (cellPad_set_host_input, g_pad_host_remap, rsx_host_mouse). De muis stuurt de
  rechterstick naar de aanwijzer; plek van pl_sprite op +0x11C (vtable 0x0061C8B8). Instelbaar: Debug Mode, Besturing. INVOER=1 op Linux.
- Klok drie keer zo snel tijdens de logo's (290 stappen) en 110 stappen na het openen van a??.img (g_klok_turbo). LADEN=gewoon zet dat uit.

## Dertiende versie (testversie 11)
- SPU_DMA_REPEAT_SECS=4000000: de waakhond in spu_dma.h zette na 30 s twee SPU-taken stil (img 9, pc 0x052F4) die gewoon op werk wachtten.
  Daarna kwam label 0x4A0 nooit meer en stond het spel vast. Een keer gezien, in a431_DCN_La.
- Robot: heel het spel afgelopen, a11 tot en met a74 en de aftiteling. De lijst met effecten dekt nu alle levels.
- RSX_FP_SANITY=1: bij een wissel van level wijst een laatste tekening soms naar geheugen dat al iets anders bevat (19 van 446 regels in de
  opname). Zo'n "programma" gaat niet meer naar de shadervertaler (die van Wine ging er zelfs op stuk). schoon.py haalt ze uit de lijst.
- Oude crash 0x432004 na de aftiteling opnieuw gezien in a11_KK2_Lg (Linux, geheugenslot stond per ongeluk uit: SLOTOFF moet het adres van
  vm_base zijn). Met het slot aan niet teruggekomen in a11. Op Windows vangt [slot] hem op: de schrijfactie wordt teruggedraaid.
- PS3RECOMP_BAD_SHADER=<bestand> bewaart de tekst van een programma dat niet vertaald raakt (Vulkan).

## Twaalfde versie (testversie 10)
- Klok (main.cpp frame_clock): vblank loopt op de performance counter (59,94 Hz) in plaats van GetTickCount64 (stappen van 15,6 ms).
  Een beeld dat meer dan twee periodes duurt, wordt meteen afgerond en de vblank gaat vanaf daar verder (FLIP_LATE=0 zet dat uit). Nooit
  sneller dan 29,97: de handler 0x3F50B0 heeft twee vblanks per beeld nodig (label 2 -> 1 -> 0).
- Effecten vooraf klaarzetten: PS3RECOMP_GUEST_DIR neemt per pijplijn een regel op (guest_pipelines.txt + guest_programs.bin, werkt ook op
  Linux met /tmp/leeg). RSX_GUEST_WARM=<map>[;<map>] (rsx_draw_engine.c, eng_guest_warm_step) vertaalt die lijst bij de start en laat ze door
  de bouwdraden op laagste prioriteit maken. Bytecode in opslag\\shaders (PS3RECOMP_DXBC_CACHE). De lijst bevat spelcode: niet in dit pakket.
- Controllers via SDL2 (PS3RECOMP_PAD_SDL2=ON, SDL2.dll uitgesteld geladen met lld --delayload; importbibliotheek met llvm-dlltool).
  PAD_BACKEND=xinput: zoals voorheen.
- Log: RSX_HITCH_LOG=90, en een meting vanzelf na 10 s onder 25 beelden/s.
- ronde.py: robot die het spel scene per scene afloopt met go_to_next_layer(1). Standen per curtain in jobs/saves.
- Onbekende imports 0xA03EF587 / 0xC07896F9 = cellGemPrepareCamera / PrepareVideoConvert (PlayStation Move): onschuldig.

## Elfde versie (testversie 9)
- puppeteer/texpak.cpp: vervangt texturen via rsx_draw_engine_set_texture_standin. Sleutel = 64 stukjes van 32 bytes uit de grootste laag.
  texturen-hd*.pak (PUPTEX1, tabel van 40 bytes per textuur, DXT1/DXT5 met eigen lagen) en PNG's in texturen-eigen (sleutel in de naam).
- Bestanden: *.img.dc = DCPF (blokken van 0x170000, elk een "segs"); *.paz = segs met daarin PFPF (map met namen, stukjes van 8 tekens
  achterstevoren); rou_hed.img.dc = 23 PFPF-mappen: a11..a74 en dddd.img. GTF versie 0x02000000. In .paz telt het begin vanaf de datakop.
- texturen-maken/: uitpakken, kiezen (kleurtexturen tot 1024), Real-ESRGAN general-x4v3 (via onnxruntime, met een deel van het originele detail
  terug), DXT met stb_dxt. Nu: Act 1, menu's, personages uit dddd.img (1204 stuks, 266 Mpix, ruim een uur). Hele spel: ongeveer 2.000 Mpix.
- Randverzachting meet nu op de wortel van de helderheid.

## Tiende versie (testversie 8)
- puppeteer/beeld.cpp: resolutie (RSX_SCALE), randverzachting op de videokaart en tussenbeelden (60 beelden/s).
- EDGE MLAA: het spel kopieert het beeld (doel s2) naar 0x49600000, de SPU-taken schrijven naar 0x499C0000, daarna leest de RSX dat.
  Haak 0x5E3C1C (start van de taken) geeft meteen het klaar-sein; g_rsx_guest_copy vervangt de kopie, g_rsx_guest_copy_out is het
  adres waar de textuur gelezen wordt. Titelscherm: 91 -> 60 ms processortijd per beeld (Linux, 2 kernen).
- Tijd: 0x83E00 zet de beeldsnelheid (0x98EBE8 = 59,94; 0x98EBEC = 2/59,94 = tijdstap, 73 lezers via 0x8412C). Scripts tellen in beelden:
  het spel blijft dus op 30 en de videokaart maakt er beelden tussen (blokken zoeken van 40x23 tot 320x180, vanuit het tussenbeeld).
  tbtest.py: beeld i raden uit i-1 en i+1: herhalen 24,9 dB, mengen 27,2 dB, tussenbeeld 30,2 dB.
- rsx_present_pair (rsx_present_pace.c): twee beelden per spelbeeld via de presentatiedraad van D3D12.
- Nog niet gemeten op een echte videokaart: kosten van de tussenbeelden en de gelijkmatigheid ([present-stats] in het log).

## Negende versie (testversie 7)
- Debug Mode: puppeteer/debugmode.cpp (menu, cheats, camera, pauzeknop), dbg_ui.* (tekenlaag), dbg_studio.* (modellen),
  dbg_params.inc (519 waarden: objectplaats +0x3C). Haken: 0x24030, 0x4742D0, 0x97B30 (update), 0x3821BC (script), 0x43E20 (render),
  0x5BBA24 (pauze). Teken-haken in libs/video/rsx_debug_view.h, controllerfilter g_pad_filter in cellPad.c.
- De 141 schakelaars van de makers staan nog in de EBOOT (tabel 0x816D00, stap 40), maar de code die ze leest is er niet meer.
- Pauzeobject: menu = rd32(p+0x50+4*rd32(p+0x64)); cursor +0x34, keuze +0x38. Camera: ook de renderknoop (+4) meeschrijven.
- Gasten-code aanroepen altijd met de echte ppu_context (anders draait lwarx/stwcx eindeloos), daarna terugzetten.
- EDGE gooit achterkanten weg op de SPU: de studio draait daarom de echte spelcamera rond het model.
- Alle 11 scenes van a12 overgeslagen tot Curtain 3 met het geheugenslot aan: geen crash en geen [slot]-regel.
- D3D12 geeft het geheugen van grote modellen vrij zodra ze een eigen buffer hebben: g_rsx_dbg_verts laat ze opnieuw
  omzetten zolang de studio kijkt (anders crash in studio::teken, alleen in D3D12 en in een level).
- Crash van testversie 5: dader nog NIET gevonden.

## Achtste versie (testversie 6)
- Crash van testversie 5 (t=1652 s, level 2): sprongtabel in func_00431C54 (0x432004) las 0, dus het programmagebied in het
  spelgeheugen was overschreven. Dader nog NIET gevonden. windows_start.h zet 0x11000-0x762000 nu 8 s na het laden op slot:
  een schrijfpoging wordt als [slot] in het log gezet en teruggedraaid. Zelftest: PUPPETEER_SLOTTEST=1.
- D3D12 weigert BC-plaatjes waarvan de maat geen veelvoud van 4 is: rsx_draw_engine.c pakt die uit naar RGBA8
  (g_rsx_be_bc_align4; elders te testen met RSX_BC_UNPACK=1).
- PPU-code met -O2 -march=haswell -ffp-contract=off (was -O1): hoofddraad ca. 18% minder rekentijd per beeld.
- Level 2 (a12) start via Continue met een bestaande opslag; de eerste scenes zijn bekeken.

## Werkt
- Opstarten, trofeeen (63), de logo's en het volledige titelscherm met belichting.
- Menu: New Game, aantal spelers, "Start the game?".
- De intro, het pauzemenu (START) met "Skip", en de eerste speelscene in de kerker: Kutaro loopt met de linkerstick,
  de kat vliegt mee, uitleg "Move" en daarna "Search".
- 16.112 PowerPC-functies en 18 SPU-programma's omgezet (ook de WWS-jobverdeler, zie hulpscripts/wwspm.sh).

## Nieuw in deze versie (testversie 5)
- F9-metingen van de test-pc (testversie 4, 12,5 beelden/s): PhysicsStep 65 van de 80 ms, met ~40 keer 1,45 ms slaap achter elkaar.
  Oorzaak: sq_backoff in cellSpurs.c deed Sleep(1) na 64 keer kijken (Windows maakt daar 1,45 ms van), en de SPU-taken wachtten
  dan weer op de PPU. Nu 3 ms wijken (SPURS_QUEUE_YIELD_US, SPU_LLAR_YIELD_US) en dan pas slapen.
- SPU-kommagetallen: SPU_FLOAT_RZ_X86 (spu_helpers.h) met MXCSR op afronden naar nul + FTZ + DAZ. Bit voor bit gelijk aan de exacte
  vorm (hulpscripts/kommatest, 3 miljoen tests per bewerking). job_B03C 1,5x en geluid 1,4x sneller. Vervangt SPU_NATIVE_FLOAT.
- spu_lockline_lock: MinGW gebruikt nu dezelfde beleefde lus als MSVC in plaats van een kale test-and-set.
- Daarna de volgende rem: hoofddraad ~48 ms, waarvan ~22 ms cellSpursEventFlagWait op de EDGE-jobs.

## Nieuw in testversie 4
- de test-pc met testversie 3: 17 minuten zonder crash, 10-30 beelden/s (titel 14, intro 19, einde kerker 10).
- De EDGE-jobs (geom-jobchain) lopen nu op 4 kernen tegelijk: SPURS_JC_THREAD_PAR. Voorwaarde: elke job krijgt een SPU-nummer uit
  de prioriteitstabel van zijn keten, want elke SPU heeft een eigen uitvoerbuffer. Verkeerd nummer = halve gordijnen weg (gordijn.sh
  telt dat). De toolkit las die tabel niet als hij op de stack of heap stond.
- FluidSim (spu_0000) met SPU_NATIVE_FLOAT: 3x sneller. job_B03C verdraagt dat niet (het hele gordijn verdwijnt).
- --regcache geprobeerd: MLAA en FluidSim werden trager, niet gebruikt.
- BroadPhase wacht vooral op zichzelf: SPU_LLAR_QUICK (2048 bij 8+ draden) stelt de slaap van 1 ms uit. Te hoog kost beelden bij weinig kernen.
- RSX_VSYNC=2: niet wachten en niet scheuren. F9 in Windows legt 4 s vast (ftrace_report.py leest het).

## Nieuw in testversie 2 en 3
- Windows-versie (testversie 3), gebouwd op Linux met clang 18 + mingw-w64: zie windows/confwin.sh en mingw.cmake.
  Opstartcode in puppeteer/windows_start.h (zoekt het spel, leest Puppeteer.ini, logboek, foutmelding met adres).
  Getest in Wine met software-Vulkan: titel, menu, intro, 3D-film. Kerker in testversie 1. Testversie 2 liep
  7 minuten op een GTX 1650 (D3D12), zonder crash, 3-10 beelden/s: 345 s van de 436 s ging naar de SPU-interpreter.
- De 18 losse SPURS-jobs (geluid, EDGE-vormen, zichtbaarheid) zijn omgezet naar C op LS 0x4000 (hulpscripts/jobs.sh,
  puppeteer/puppeteer_jobs.cpp). Geluid: 22% -> 89% van de blokken gevuld op 2 kernen met software-Vulkan ernaast.
  PUPPETEER_JOBS_INTERP=1 zet ze uit (werkt alleen als omgevingsvariabele, niet in Puppeteer.ini).
- De 11 WWS-modules (EDGE-vormen, C0DEC0DE in de EBOOT) zijn omgezet met --reloc (hulpscripts/zetom.py). Met de extra ingangen
  (begin van elk stuk code na een sprong) blijft er van titel tot kerker 1 stap interpreterwerk over. Mist er nog iets, dan
  staat er een keer "[spu-entry] img=.. pc=.." in het logboek: zet het in jobs/ingangen.txt.
- Toolkit: 8 plekken voor geladen modules, oudste eruit (was 4, daarna weigeren).
- Geheugenlek: elke jobketen liet 270 kB achter (0,4 MB/s bij 1,5 beeld/s). Contexten worden nu hergebruikt.
- Windows: Direct3D 12 is standaard, Vulkan kan via Puppeteer.ini (cmake -DPS3RECOMP_RSX_VULKAN=ON met VULKAN_SDK gezet).
- SPU-code wordt gebouwd met -mavx2 -mfma en SPU_LS_PROBES=0. SPU_JOBPROF=20 meet de tijd per job.

## Opgelost in de vierde versie
- Lua-fouten sloten het spel af: setjmp/longjmp (0x48C258/0x48C37C, alleen gebruikt door luaD_rawrunprotected 0x46C560)
  werkt nu met een C++-uitzondering in puppeteer_hle.cpp. Vraagt --hook 0x46C560 --hook 0x48C37C (zie relift.sh).
- 16-bits schaduwkaarten (DEPTH16, 0x92) werden niet aan de lampen gekoppeld: de volgspot was zwart, de andere lampen half.
- dddd.img is nu het echte bestand; daarin zitten de personagemodellen.

## Opgelost in de vorige versies
- Lege geometrie en "FIFO resync (jump-park)": het JOBLIST-commando van SPURS-jobketens ontbrak.
- Hangen bij de laadmaan: GuiSetup-draden liepen door elkaar (PS3_SERIAL_THREADS=GuiSetup).
- Hangen in de hoofddraad: de grafische handlers krijgen een eigen draad (GCM_HANDLER_THREAD=1).
- Kapotte beelden na het opstarten: flip-handler kwam te vroeg (GCM_FLIPCB_ONTICK=1, GCM_FLIP_STATUS_STRICT=1).
- Zwarte belichting: shader-opcodes PK2H/UP2H e.a. en G8B8-diepte die als X16 gelezen wordt.
- Randverzachting op de SPU (MLAA): de kopie van het beeld naar het hoofdgeheugen is ingebouwd en wacht nu op de
  tekenopdrachten. Zonder dat wachten werd het vorige beeld gekopieerd en liep alles wit uit.
- De wachttijd op een semafoor (GCM_SEMA_ACQUIRE_MS) werd niet teruggezet, waardoor elke 5 s een onaf beeld verscheen.

## Bekende problemen
- De rest van level 1 is nog niet gespeeld.
- a12 t/m a74 (de andere levels) zijn in deze test nog lege bestanden.
- [mfc] REJECTED ... size=0 in de physics-taak (beeld 10).
- Snelheid is nog niet te beoordelen: alleen getest met software-Vulkan zonder videokaart (rond 1 beeld/s in 3D).
- Geluid is alleen gemeten (opname met SDL_AUDIODRIVER=disk), niet beluisterd.

## Nog te doen
- Level 1 verder spelen, daarna de andere levels ophalen en testen.
- Snelheid meten op een echte videokaart; D3D12, controllers en volledig scherm testen.
- SPU-programma's met onbekende stukken nakijken; cellGem/cellCamera (PS Move); enkele cellSpurs-functies.

## Omzetten en bouwen
- --code-end 0x5e653c en --hook 0x20670 0x46C560 0x48C37C (zie hulpscripts/relift.sh).
- cmake met -DPS3RECOMP_DIR, -DRECOMP_DIR en -DPS3RECOMP_RSX_VULKAN=ON.
- Testen: hulpscripts/live.sh en auto.sh (de paden bovenaan aanpassen).
- PAD_FILE kan nu ook de linkerstick: "0 30 255 128" houdt hem 30 rapporten naar rechts.
- RSX_FORCE_FILE=<bestand>: "nostencil"/"noalpha" live aan en uit. RSX_TRACE_SHADOW_DIR: schaduwkaarten bewaren.
- Meten: RSX_TRACE_STEP_DIR=<map> samen met RSX_DRAW_TRACE_REQ bewaart het beeld voor elke tekenstap.

## Debugmenu
Teksten in de EBOOT: DEBUG_MENU, PlayerInvincibility, Unlimited Cut, Max Life, All Skills, NextLayerDisp,
NextRouteDisp, KutaroCollDisp, SetupList/StageList_Debug.txt, "eval script/scrap.lua" (Lua 5.1).

## Zestiende versie (testversie 14, 25 december 2026)
- Debugmenu in het Engels (`puppeteer/taal.cpp`: een lijst Nederlands -> Engels, toegepast in `ui::tekst`, `ui::breed` en `fm`). Regel "Language" in het hoofdmenu wisselt; bewaard als `TAAL=en|nl` in Puppeteer.ini. Zonder TAAL is het Engels.
- Geen tussenbeelden in de studio: een snel draaiend model rafelde.
- Filmrecorder voor de trailer (alleen Linux): `/tmp/film` en `hulpscripts/film.py`.
- Bij de tijgerbaas (a13_HT2_Lb) blijft het rechterdoek dicht als je de scenes ervoor overslaat met go_to_next_layer: het levelscript sluit en opent dat doek zelf (Request_close_curtain).

## Vijfentwintigste versie (download 0.1.6): toetsen die Steam van de controller maakt
- GitHub issue 2: kruisje springt en opent ook het menu. Vermoeden: Steam's Desktop Layout maakt van kruisje/A een Enter, en Enter is bij ons Start. Nog niet bevestigd door de speler.
- puppeteer/pad_echo.h: een toets of muisknop die binnen 80 ms van een nieuwe controllerknop komt, telt niet mee tot hij los is. Alleen als er de laatste 30 s een controller gebruikt is wacht een toets 60 ms.

## Vierentwintigste versie (download 0.1.5): vaste tikken, geen wachten op het eigen beeld
- Speler: "hapert bij snelle overgangen". Logboek van 0.1.4 (GTX 1650): 24 tot 28 beelden/s, videokaart maar half bezig, honderden beelden van precies 50 ms (3 tikken i.p.v. 2).
- Fout 1: frame_clock riep cellGcmTickVBlank en daarna cellGcmTickFlip. Leest een draad van het spel daartussen, dan ziet hij de tik zonder "beeld getoond" en wacht hij een
  tik extra. Nagespeeld met VBLANK_HZ=8 en 20 us ertussen: 3 tot 10% van de beelden. Nu een oproep (cellGcm_request_tick); 0 tot 2 op de 300. Meten: KLOK_LOG=1.
- Fout 2: met tussenbeelden (60) zijn er twee presents per beeld en telde ENG_INFLIGHT in presents: na elk beeld wachtte de tekenaar op de videokaart voor datzelfde beeld
  (722 keer 17 ms in het logboek). In pair-stand nu vier presents.
- Een beeld dat pas in de tweede tik klaar is wordt meteen gemeld; dat gaf eerst ook 3 tikken. De tikhandler van het spel (0x3F50B0) telt niets, dus een extra tik maakt het spel niet sneller.
- De zeven shaders van het theaterlicht worden bij het eerste getoonde beeld op een eigen draad gemaakt (het eerste levelbeeld duurde 437 ms).
- build_game.py bewaart de vertaalde stukken (parts, 120 MB) met kit/code.txt: verandert alleen onze eigen code, dan is bijwerken alleen nog koppelen. Vanaf 0.1.5; naar 0.1.5 moet alles nog een keer.
- Slaat een speler het bijwerken over, dan zet de launcher PS3RECOMP_GCM_FLIP_PACING=adaptive voor het oude spel (haalt fout 1 grotendeels weg).

## Drieentwintigste versie (download 0.1.4): geen haperingen meer door nieuwe effecten
- Spelers misten de map shaders (guest_programs.bin is spelcode). Elk nieuw effect kostte dan 8 ms wachten per beeld en een voorwerp dat even wegbleef:
  153 keer tot in a12 (Wine, Vulkan), met de lijst 7, en die 7 staan er nu ook in (441 pijplijnen, 323 programma's).
- Alle programma's staan letterlijk in de spelbestanden, op ingebakken getallen na (die doen er voor de vertaling niet toe): 49 blokken in EBOOT.elf, dddd.img,
  19/*.paz en a??.img.dc. effects/places.txt = soort, naam (hash van de motor), maat, bestand, begin van het blok "segs" (-1 = los), plek, FNV-1a van wat er staat.
  Tekenprogramma's staan er zoals in het geheugen, hoekpuntprogramma's met omgekeerde bytes per woord.
- De launcher maakt shaders vlak voor het spelen (voor_start), als effects.txt niet gelijk is aan effects/version.txt. Het bouwpakket is gelijk gebleven.
- De launcher zet ook RSX_HITCH_LOG=50 en RSX_GPU_TIME=1: haperingen en de tijd van de videokaart komen in het logboek.
- Nog open: op een GTX 1650 (laptop) 28 beelden/s in levels, ook met het licht op 1/4. Eerst de regels [gpu-time] uit een nieuw logboek bekijken.

## Tweeentwintigste versie (download 0.1.3): RPCS3 vanzelf ophalen
- launcher/rpcs3.h: vindt de launcher geen bruikbare RPCS3, dan haalt hij (na een klik, of met --get-rpcs3) de nieuwste uitgave van RPCS3/rpcs3-binaries-win via
  api.github.com, controleert de sha256 van de makers, pakt alleen rpcs3.exe en de dll's uit in rpcs3-tijdelijk, zet EBOOT.BIN om en ruimt alles op.
- 7z lezen: C-code van 7-Zip (launcher/7z, publiek domein). RPCS3 pakt in met `7z a -m0=LZMA2 -mx9`, dus LZMA2 met BCJ2.
- Proef zonder internet: bouw.sh met -DRPCS3_BRON en -DRPCS3_BEGIN naar een eigen server. De echte download is alleen op een gewone pc te proberen.
- Ontbreekt Visual C++ van Microsoft, dan mislukt RPCS3: de launcher zegt dat en geeft de link.
- Taal van het spel kiezen in de launcher en RecompLauncher (vraag 1 op GitHub): PS3_LANG in Puppeteer.ini, leeg = taal van Windows. De map op de schijf is
  het taalnummer van de PS3 plus 1 (05 = Duits, 19 = Engels). Het bouwpakket is gelijk gebleven: wie bijwerkt, hoeft het spel niet opnieuw te maken.
- 0.1.2 is nooit uitgebracht; alles daarvan zit in 0.1.3.

## Eenentwintigste versie (download 0.1.2): alleen nog een ISO of map kiezen
- launcher/elf.h: zoekt RPCS3 (naast het spel, bureaublad, documenten, downloads, Program Files, EmuDeck, schijven tot drie mappen diep; nieuwste eerst) en
  laat die EBOOT.BIN omzetten met `rpcs3.exe --decrypt`, zonder venster en zonder firmware. Er wordt met een kopie in eboot-tijdelijk gewerkt.
  Een RPCS3 zonder de tekst "Decrypt PS3 binaries" is te oud. Staat RPCS3 open, dan vragen we om het te sluiten. Zo staan er geen sleutels in dit project.
- launcher/iso.h: een versleutelde ISO wordt uitgepakt met het sleutelbestand ernaast (.dkey: 32 hextekens, .key: 16 bytes). AES-128-CBC per sector, IV = sectornummer;
  de open stukken staan in sector 0.
- Andere uitgave: version-info.txt met titel, grootte en controlesommen per deel. Is de EBOOT.elf precies gelijk, dan mag de titel anders zijn.
- pkg: alleen herkend (nummer op 0x37), nog niet bruikbaar. Er is een speler met een eigen digitale versie nodig om de adressen te vergelijken.
- recomplauncher.json: "eboot" is nu optioneel en neemt ook rpcs3.exe. --eboot neemt rpcs3.exe, EBOOT.elf of EBOOT.BIN.

## Twintigste versie (download 0.1.1): RecompLauncher
- Launcher zonder venster: --prepare (bouwen, met "progress" en "wrong-input" op de uitvoer) en --play (meteen starten). Afsluitcodes 20, 21, 22.
- g_data: het gebouwde spel, Puppeteer.ini, opslag en logs staan in RECOMPLAUNCHER_DATA of --data; zonder die twee naast de launcher, zoals eerst.
- De download heeft Puppeteer.default.ini in plaats van Puppeteer.ini, zodat een nieuwe versie de instellingen niet overschrijft.
- Onder RecompLauncher staat het logboek in logs/Puppeteer.log.

## Negentiende versie (download 0.1.0): het spel wordt bij de speler gemaakt
- builder/build_game.py: van EBOOT.elf tot Puppeteer.exe. De omzetting is tekst voor tekst gelijk aan die van testversie 16 (24 PPU-bestanden bij
  --chunk-lines 100000, en alle 48 SPU-programma's). De 17 SPU-ELF's uit de EBOOT zonder extra opties; wwspm met --return-entries; jobs, WWS en het
  rekenblok zoals zetom.py. Standaard --chunk-lines 30000: kleinere stukken, ca. 330 MB geheugen per compiler.
- Onze eigen code zit als objectbestanden in de kit en wordt alleen gelinkt. clang 18.1.8 (llvm-mingw) met de koppen en bibliotheken van
  Ubuntus mingw-w64, zodat het resultaat hetzelfde is als dat van windows/confwin.sh.
- params.py maakt de lijst met instelbare waarden (dbg_params) uit EBOOT.elf; die staat dus niet meer in de broncode.
- Launcher: knop "Spel maken", in een taak (job object) die stopt met de launcher, verder waar het was, log in Puppeteer-build-log.txt.
  Puppeteer.exe.txt onthoudt met welke kit het spel gemaakt is.

## Achttiende versie (testversie 16)
- Vastlopen "texture ... failed: 0x8007000E": eng_fallback_depth hield 8 dieptebuffers bij; het theaterlicht en de tussenbeelden vragen er 13.
  De rest werd elk beeld opnieuw gemaakt en nooit vrijgegeven (4 GB vol in ca. 15 s). Nu 64, en de oudste gaat weg.
- Debug Mode in het pauzemenu: het spel laat zijn eigen regel los (pauze_kies: 0x59E7C8 / 0x59E83C met beweging 7 en 1, terug met 5 en 6),
  in plaats van hem donker te verven. 0x5BBA24 loopt alleen bij het openen; de haak zit na 0x97B30.
- Theaterlicht: rem() rekent op 1/3 of 1/4 als een spelbeeld gemiddeld boven 36 ms komt, en gaat terug als dat niets oplevert. LICHT_DEEL=2..4.

## Zeventiende versie (testversie 15, 25 december 2026)
- Theaterlicht (`puppeteer/licht.cpp`, shaders in `puppeteer/licht/*.hlsl`, `bak.py` maakt er `licht_shaders.inc` van). Loopt in `naar_spu` vlak voor de randverzachting en voor de HUD. Lagen: t0 diepte (GB = 16 bit lineair, 0,1..100), t1 richting (kijkruimte), t2 glans, t3 kleur.
- Lampen: `ontleed` haalt matrix, kleur, bereik en sterkte uit de tekst van het lampprogramma (daarom staat `g_rsx_dbg_keep_src` altijd aan); de plek volgt uit de matrix. Vullicht (dichter dan 4, verder dan 60, of te breed zonder schaduw) krijgt geen bundel.
- Instelling `LICHT=uit|mooi|ultra`, regel "Theatre lighting" onder Graphics. Alleen in levels, niet in menu's.
- Proberen zonder bouwen (Linux): shaders in `/tmp/licht/`, `/tmp/licht/nieuw`, `/tmp/licht/stand`, `/tmp/licht/stil`; `voorna.sh` maakt voor- en na-foto's.
