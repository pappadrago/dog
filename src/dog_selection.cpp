#include "dog_selection.h"
#include "bn_keypad.h"
#include "bn_core.h"
#include "bn_format.h"
#include "bn_vector.h"
#include "bn_string_view.h"
#include "bn_sprite_animate_actions.h"
#include "bn_sprite_items_fox1632.h"
#include "bn_sprite_items_enemies.h"
#include "bn_sprite_items_enemies2.h"
#include "bn_regular_bg_ptr.h"
#include "bn_regular_bg_items_cover.h"
#include "bn_regular_bg_items_bg_s1.h"

#include "bn_sprite_items_bat.h"
#include "bn_sprite_items_volti.h"

#include "bn_music.h"
#include "globals.h"
#include "save_data.h"

namespace
{
    // ------------------------------------------------------------------
    // Cameo dei nemici (solo schermata titolo)
    // ------------------------------------------------------------------
    struct cameo_look { const bn::sprite_item* item; int tile; };

    constexpr cameo_look CAMEO_LOOKS[] = {
        { &bn::sprite_items::enemies,  0 },
        { &bn::sprite_items::enemies,  3 },
        { &bn::sprite_items::enemies,  6 },
        { &bn::sprite_items::enemies,  9 },
        { &bn::sprite_items::enemies,  12 },
        { &bn::sprite_items::enemies,  15 },
        { &bn::sprite_items::enemies,  18 },
        { &bn::sprite_items::enemies,  21 },
        { &bn::sprite_items::enemies2, 15 },
        { &bn::sprite_items::enemies2, 9 },
    };
    constexpr int NUM_CAMEO_LOOKS = sizeof(CAMEO_LOOKS) / sizeof(CAMEO_LOOKS[0]);

    // ------------------------------------------------------------------
    // Sfondo comune a tutte le schermate del menù
    // ------------------------------------------------------------------
    struct sfondo
    {
        bn::regular_bg_ptr bg0;
        bn::regular_bg_ptr bg1;
        bn::regular_bg_ptr cover;

        sfondo() :
            bg0(bn::regular_bg_items::bg_s1.create_bg(0)),
            bg1(bn::regular_bg_items::bg_s1.create_bg(1)),
            cover(bn::regular_bg_items::cover.create_bg(0))
        {
            bg0.set_priority(3);
            bg1.set_priority(3);
            cover.set_y(-24);
        }

        // Un frame: scorrimento parallasse + bn::core::update()
        void frame()
        {
            (void)g_rng.get_int();   // come prima: tiene "vivo" il generatore con i tempi dell'utente
            bg0.set_x(bn::fixed(-0.1) + bg0.x());
            bg1.set_x(bn::fixed(-0.2) + bg1.x());
            bn::core::update();
        }
    };

    using testo_t = bn::vector<bn::sprite_ptr, 64>;

    void scrivi(bn::sprite_text_generator& gen, int y, const bn::string_view& s, testo_t& out)
    {
        gen.set_center_alignment();
        gen.generate(0, y, s, out);
    }

    // ------------------------------------------------------------------
    // 1) Titolo: START + musica ON/OFF
    // ------------------------------------------------------------------
    void schermata_titolo(bn::sprite_text_generator& gen, sfondo& sf, bool primo_avvio)
    {
        static constexpr int      CAMEO_Y = 64;
        static constexpr bn::fixed CAMEO_EDGE_X = 150;
        static constexpr bn::fixed CAMEO_TARGET_OFFSET = 20;
        static constexpr bn::fixed CAMEO_WALK_SPEED = 0.5;
        static constexpr bn::fixed CAMEO_RUN_SPEED = 2.0;

        sf.cover.set_visible(true);

        bn::sprite_ptr cane = bn::sprite_items::fox1632.create_sprite(-100, -48, 0);
        bn::sprite_animate_action<14> cane_anim = bn::create_sprite_animate_action_forever(
            cane, 6, bn::sprite_items::fox1632.tiles_item(),
            42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55);

        testo_t txt;
        scrivi(gen, 0, "premi START per iniziare", txt);

        testo_t txt_musica;
        auto aggiorna_testo_musica = [&]()
            {
                txt_musica.clear();
                scrivi(gen, 16, g_music_on ? "musica: ON (SELECT)" : "musica: OFF (SELECT)", txt_musica);
            };
        aggiorna_testo_musica();

        int cameo_look_idx = 0;
        bool cameo_da_sinistra = true;
        int cameo_fase = 0;
        bn::fixed cameo_x;
        bn::optional<bn::sprite_ptr> cameo_sprite;
        bn::optional<bn::sprite_animate_action<4>> cameo_anim;

        auto spawn_cameo = [&](bool da_sinistra, int look_idx)
            {
                const cameo_look& look = CAMEO_LOOKS[look_idx];
                cameo_da_sinistra = da_sinistra;
                cameo_x = da_sinistra ? -CAMEO_EDGE_X : CAMEO_EDGE_X;
                cameo_fase = 0;
                cameo_sprite = look.item->create_sprite(cameo_x, CAMEO_Y, look.tile);
                cameo_sprite->set_horizontal_flip(!da_sinistra);
                cameo_anim = bn::create_sprite_animate_action_forever(
                    *cameo_sprite, 8, look.item->tiles_item(),
                    look.tile + 0, look.tile + 1, look.tile + 2, look.tile + 1);
            };
        spawn_cameo(true, 0);

        if (primo_avvio)
            g_fade_screen(false);

        while (true)
        {
            cane_anim.update();

            bn::fixed target_x = cameo_da_sinistra ? CAMEO_TARGET_OFFSET : -CAMEO_TARGET_OFFSET;
            if (cameo_fase == 0)
            {
                cameo_x += cameo_da_sinistra ? CAMEO_WALK_SPEED : -CAMEO_WALK_SPEED;
                if ((cameo_da_sinistra && cameo_x >= target_x) ||
                    (!cameo_da_sinistra && cameo_x <= target_x))
                {
                    cameo_fase = 1;
                    cameo_sprite->set_horizontal_flip(cameo_da_sinistra);
                    const cameo_look& look = CAMEO_LOOKS[cameo_look_idx];
                    cameo_anim = bn::create_sprite_animate_action_forever(
                        *cameo_sprite, 3, look.item->tiles_item(),
                        look.tile + 0, look.tile + 1, look.tile + 2, look.tile + 1);
                }
            }
            else
            {
                cameo_x += cameo_da_sinistra ? -CAMEO_RUN_SPEED : CAMEO_RUN_SPEED;
                if ((cameo_da_sinistra && cameo_x <= -CAMEO_EDGE_X) ||
                    (!cameo_da_sinistra && cameo_x >= CAMEO_EDGE_X))
                {
                    cameo_look_idx = (cameo_look_idx + 1) % NUM_CAMEO_LOOKS;
                    spawn_cameo(!cameo_da_sinistra, cameo_look_idx);
                }
            }
            cameo_sprite->set_x(cameo_x);
            cameo_anim->update();

            sf.frame();   // il frame viene consumato PRIMA di leggere i tasti: niente "doppio click" fra schermate

            if (bn::keypad::start_pressed())
                return;

            if (bn::keypad::select_pressed())
            {
                g_music_on = !g_music_on;
                salva_musica(g_music_on);
                if (g_music_on)
                    bn::music_items::superfrog_title.play(0.25);
                else
                    bn::music::stop();
                aggiorna_testo_musica();
            }
        }
    }

    // ------------------------------------------------------------------
    // 2) Scelta giocatore (mock: solo scritte; l'immagine coi volti andrà
    //    sopra, nella fascia y = -56..-8, usando sf.cover o un nuovo bg)
    // ------------------------------------------------------------------
    constexpr const char* NOMI_GIOCATORI[5] = { "MARGHERITA", "ENEA", "MAMMA", "PAPA'", "OSPITE" };

    // posizioni del testo (centro) per ciascun giocatore
    constexpr int POS_X[5] = { -56, 56, -56, 56, 0 };
    constexpr int POS_Y[5] = { 8, 8, 28, 28, 52 };

    // movimento del cursore: [corrente][su, giu, sinistra, destra]
    constexpr int NAV[5][4] = {
        { 0, 2, 0, 1 },
        { 1, 3, 0, 1 },
        { 0, 4, 2, 3 },
        { 1, 4, 2, 3 },
        { 2, 4, 4, 4 },
    };


    /*
        // ritorna l'indice 0..4, oppure -1 se B (indietro)
    int schermata_giocatore(bn::sprite_text_generator& gen, sfondo& sf, int iniziale)
    {
        sf.cover.set_visible(false);   // qui andrà l'immagine coi 4 volti

        int sel = iniziale;
        bool dirty = true;
        testo_t txt;

        while (true)
        {
            if (dirty)
            {
                txt.clear();
                gen.set_center_alignment();
                gen.generate(0, -68, "CHI GIOCA?", txt);
                for (int i = 0; i < 5; ++i)
                {
                    bn::string<24> s = (i == sel) ? bn::format<24>("> {} <", NOMI_GIOCATORI[i])
                                                  : bn::format<24>("{}", NOMI_GIOCATORI[i]);
                    gen.generate(POS_X[i], POS_Y[i], s, txt);
                }
                gen.generate(0, 72, "B: indietro", txt);
                dirty = false;
            }

            sf.frame();

            int nuovo = sel;
            if (bn::keypad::up_pressed())         nuovo = NAV[sel][0];
            else if (bn::keypad::down_pressed())  nuovo = NAV[sel][1];
            else if (bn::keypad::left_pressed())  nuovo = NAV[sel][2];
            else if (bn::keypad::right_pressed()) nuovo = NAV[sel][3];
            if (nuovo != sel) { sel = nuovo; dirty = true; }

            if (bn::keypad::a_pressed() || bn::keypad::start_pressed())
                return sel;
            if (bn::keypad::b_pressed())
                return -1;
        }
    }

    */

    // Indici dei frame di bat.png: i 4 quarti del ritratto 128x128
    constexpr int BAT_TILE_TL = 0;
    constexpr int BAT_TILE_TR = 1;
    constexpr int BAT_TILE_BL = 2;
    constexpr int BAT_TILE_BR = 1;

    constexpr int RITRATTO_X = -56;   // centro del ritratto 128x128 (occupa x -120..8, y -64..64)
    constexpr int RITRATTO_Y = 0;
    constexpr int LISTA_X = 64;       // colonna dei nomi a destra (x 8..120)

    // ritorna l'indice 0..4, oppure -1 se B (indietro)
    int schermata_giocatore(bn::sprite_text_generator& gen, sfondo& sf, int iniziale)
    {
        sf.cover.set_visible(false);

        // 4 sprite 64x64 affiancati = un'unica immagine 128x128
        const int tiles[5][4] = { 
            { 0, 1, 4, 5 },
            { 2, 3, 6, 7 },
            { 10, 11, 14, 15 },
            { 8, 9, 12, 13 },
            { 16, 17, 20, 21 },
        };

        int sel = iniziale;
        bool dirty = true;
        testo_t txt;
        bn::vector<bn::sprite_ptr, 4> ritratto;
        while (true)
        {
            if (dirty)
            {
                ritratto.clear();
                for (int i = 0; i < 4; ++i)
                {
                    int x = RITRATTO_X + (i & 1 ? 32 : -32);
                    int y = RITRATTO_Y + (i & 2 ? 32 : -32);
                    bn::sprite_ptr s = bn::sprite_items::volti.create_sprite(x, y, tiles[sel][i]);
                    s.set_bg_priority(2);
                    ritratto.push_back(bn::move(s));
                }
                txt.clear();
                gen.set_center_alignment();
                gen.generate(LISTA_X, -68, "CHI GIOCA?", txt);
                for (int i = 0; i < 5; ++i)
                {
                    bn::string<24> s = (i == sel) ? bn::format<24>("> {} <", NOMI_GIOCATORI[i])
                        : bn::format<24>("{}", NOMI_GIOCATORI[i]);
                    gen.generate(LISTA_X, -40 + i * 20, s, txt);
                }
                gen.generate(LISTA_X, 72, "B: indietro", txt);
                dirty = false;
            }

            sf.frame();

            if (bn::keypad::up_pressed())
            {
                sel = (sel + 4) % 5;
                dirty = true;
            }
            else if (bn::keypad::down_pressed())
            {
                sel = (sel + 1) % 5;
                dirty = true;
            }

            if (bn::keypad::start_pressed())
                return sel;
            if (bn::keypad::b_pressed())
                return -1;
        }
    }

    // ritorna -1 = indietro, 0 = nuova partita, n >= 1 = continua dal livello n
    int schermata_partita(bn::sprite_text_generator& gen, sfondo& sf,
        const char* nome, const player_save& ps)
    {
        sf.cover.set_visible(false);

        int sel = 1;                      // 0 nuova, 1 continua, 2 indietro
        int livello = ps.livello_max;
        bool dirty = true;
        testo_t txt;

        while (true)
        {
            if (dirty)
            {
                txt.clear();
                gen.set_center_alignment();
                gen.generate(0, -56, nome, txt);
                gen.generate(0, -40, ps.difficile ? "(difficolta': DIFFICILE)" : "(difficolta': NORMALE)", txt);

                bn::string<32> r0 = (sel == 0) ? bn::format<32>("> NUOVA PARTITA <")
                    : bn::format<32>("NUOVA PARTITA");
                bn::string<32> r1 = (sel == 1) ? bn::format<32>("> CONTINUA: LIVELLO < {} > <", livello)
                    : bn::format<32>("CONTINUA: LIVELLO < {} >", livello);
                bn::string<32> r2 = (sel == 2) ? bn::format<32>("> INDIETRO <")
                    : bn::format<32>("INDIETRO");
                gen.generate(0, -12, r0, txt);
                gen.generate(0, 8, r1, txt);
                gen.generate(0, 28, r2, txt);
                gen.generate(0, 72, "B: indietro", txt);
                dirty = false;
            }

            sf.frame();

            if (bn::keypad::up_pressed())
            {
                sel = (sel + 2) % 3;
                dirty = true;
            }
            else if (bn::keypad::down_pressed())
            {
                sel = (sel + 1) % 3;
                dirty = true;
            }

            if (sel == 1)
            {
                if (bn::keypad::left_pressed() && livello > 1)
                {
                    livello--;
                    dirty = true;
                }
                else if (bn::keypad::right_pressed() && livello < ps.livello_max)
                {
                    livello++;
                    dirty = true;
                }
            }

            if (bn::keypad::b_pressed())
                return -1;
            if (bn::keypad::start_pressed())
            {
                if (sel == 2)
                    return -1;
                return sel == 0 ? 0 : livello;
            }
        }
    }

    // ritorna 0 = NORMALE, 1 = DIFFICILE, -1 = indietro
    int schermata_difficolta(bn::sprite_text_generator& gen, sfondo& sf)
    {
        static constexpr const char* VOCI[3] = { "NORMALE", "DIFFICILE" };

        sf.cover.set_visible(false);

        int sel = g_difficulty_hard ? 1 : 0;
        bool dirty = true;
        testo_t txt;

        while (true)
        {
            if (dirty)
            {
                txt.clear();
                gen.set_center_alignment();
                gen.generate(0, -48, "DIFFICOLTA'", txt);
                for (int i = 0; i < 2; ++i)
                {
                    bn::string<24> s = (i == sel) ? bn::format<24>("> {} <", VOCI[i])
                        : bn::format<24>("{}", VOCI[i]);
                    gen.generate(0, -16 + i * 20, s, txt);
                }
                gen.generate(0, 72, "B: indietro", txt);
                dirty = false;
            }

            sf.frame();

            if (bn::keypad::up_pressed())
            {
                sel = 0;
                dirty = true;
            }
            else if (bn::keypad::down_pressed())
            {
                sel = 1;
                dirty = true;
            }

            if (bn::keypad::b_pressed())
                return -1;
            if (bn::keypad::start_pressed())
                return sel;
        }
    }

}

// ----------------------------------------------------------------------
// Macchina a stati del menù
// ----------------------------------------------------------------------
game_start dog_selection_screen(bn::sprite_text_generator& text_generator)
{
    if (g_music_on)
        bn::music_items::superfrog_title.play(0.25);
    else
        bn::music::stop();

    sfondo sf;

    enum stato_menu { TITOLO, GIOCATORE, PARTITA, DIFFICOLTA };
    stato_menu stato = TITOLO;
    bool primo_avvio = true;
    bool difficolta_da_partita = false;   // B in DIFFICOLTA: torna a PARTITA o a GIOCATORE?

    game_start out{};
    out.giocatore = GIOCATORE_OSPITE;
    out.schema = 1;

    int giocatore = 0;
    player_save ps{};

    while (true)
    {
        switch (stato)
        {
        case TITOLO:
            schermata_titolo(text_generator, sf, primo_avvio);
            primo_avvio = false;
            stato = GIOCATORE;
            break;

        case GIOCATORE:
        {
            int r = schermata_giocatore(text_generator, sf, giocatore);
            if (r < 0)
            {
                stato = TITOLO;
                break;
            }
            giocatore = r;
            out = game_start{};
            out.giocatore = r;
            out.schema = 1;

            if (r == GIOCATORE_OSPITE)
            {
                // niente lettura né scrittura SRAM: parte da zero
                difficolta_da_partita = false;
                stato = DIFFICOLTA;
            }
            else
            {
                ps = carica_giocatore(r);
                if (ps.livello_max == 0)
                {
                    difficolta_da_partita = false;   // nessun salvataggio: solo nuova partita
                    stato = DIFFICOLTA;
                }
                else
                    stato = PARTITA;
            }
            break;
        }

        case PARTITA:
        {
            int r = schermata_partita(text_generator, sf, NOMI_GIOCATORI[giocatore], ps);
            if (r < 0)
                stato = GIOCATORE;
            else if (r == 0)
            {
                difficolta_da_partita = true;
                stato = DIFFICOLTA;
            }
            else
            {
                // continua dal livello r con chiavi e powerup salvati
                out.schema = r;
                for (int i = 0; i < 32; ++i)
                    out.chiavi[i] = ps.chiavi[i];
                out.powerups = ps.powerups;
                g_difficulty_hard = ps.difficile;
                bn::core::update();   // consuma il tasto A: non deve finire nel gioco (sparerebbe il bau)
                return out;
            }
            break;
        }

        case DIFFICOLTA:
        {
            int d = schermata_difficolta(text_generator, sf);
            if (d < 0)
            {
                stato = difficolta_da_partita ? PARTITA : GIOCATORE;
                break;
            }
            g_difficulty_hard = (d == 1);
            out.schema = 1;                       // chiavi/powerups già a zero
            if (giocatore != GIOCATORE_OSPITE)
                azzera_giocatore(giocatore, g_difficulty_hard);
            bn::core::update();
            out.nuova_partita = true;
            return out;
        }
        }
    }
}