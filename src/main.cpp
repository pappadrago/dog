#include "bn_core.h"
#include "bn_random.h"
#include "bn_keypad.h"
#include "bn_camera_ptr.h"
#include "bn_music_items.h"
#include "bn_bg_palettes.h"
#include "bn_sprite_palettes.h"
#include "bn_colors.h"
#include "bn_sprite_text_generator.h"
#include "bn_format.h"
#include "bn_regular_bg_ptr.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_map_cell_info.h"
#include "bn_memory.h"
#include "round_6x6_sprite_font.h"
#include "bn_log.h"
#include "powerup_fx.h"
#include "wind_fx.h"
#include "lampo.h"

#include "bn_color.h"
#include "bn_regular_bg_ptr.h"
#include "bn_regular_bg_actions.h"
#include "bn_bg_palette_actions.h"

// Includi l'asset dello sfondo d'introduzione generato nella cartella graphics/
#include "bn_regular_bg_items_intro.h"
#include "bn_regular_bg_items_megadog.h"

#include "globals.h"
#include "save_data.h"
#include "game_constants.h"
#include "hud.h"
#include "bau.h"
#include "enemy.h"
#include "spike.h"
#include "snake.h"
#include "item.h"
#include "door.h"
#include "dog.h"
#include "dog_selection.h"
#include "game_timer.h"
#include "schemi.h"
#include "platform_map.h"
#include <bn_blending.h>
#include "piattaforma.h"
#include "healthbar.h"
#include "bomb.h"
#include "pingpong.h"


namespace
{
    // Resetta in ordine (da sinistra a destra) una serie di bn::optional.
// Chiamare con l'ordine inverso rispetto alla creazione.
    template<typename... Opts>
    void reset_all(Opts&... opts)
    {
        (opts.reset(), ...);
    }
    // Elimina tutti gli oggetti puntati dal contenitore e lo svuota.
    template<typename Vec>
    void delete_all_and_clear(Vec& v)
    {
        for (auto* p : v)
            delete p;
        v.clear();
    }

    // Versione variadica: più contenitori in una sola chiamata, nell'ordine indicato.
    template<typename... Vecs>
    void delete_all(Vecs&... vs)
    {
        (delete_all_and_clear(vs), ...);
    }
    // Dissolvenza verso il nero (true) o dal nero (false).
    // Usa il fade delle palette: agisce su tutti gli sprite e gli sfondi,
    // senza dover abilitare il blending oggetto per oggetto.
    template<typename Step>
    void fade_screen(bool to_black, Step&& step)
    {
        static constexpr int FRAMES = 60;

        for (int i = 1; i <= FRAMES; ++i)
        {
            step();

            bn::fixed intensity = to_black ? bn::fixed(i) / FRAMES
                : bn::fixed(FRAMES - i) / FRAMES;

            bn::bg_palettes::set_fade(bn::colors::black, intensity);
            bn::sprite_palettes::set_fade(bn::colors::black, intensity);
            bn::core::update();
        }
    }

    // Versione a gioco fermo (usata per il fade-out)
    void fade_screen(bool to_black)
    {
        fade_screen(to_black, []() {});
    }
}

void show_intro_screen()
{

    // 1. Crea il background statico dell'intro
    bn::regular_bg_ptr intro_bg = bn::regular_bg_items::intro.create_bg(0, 0);
    bn::regular_bg_ptr mega_bg = bn::regular_bg_items::megadog.create_bg(0, 0);



    intro_bg.set_y(-48);   // scorrimento lento verso sinistra
    mega_bg.set_y(48);   // scorrimento lento verso sinistra

    int FRAMES = 180;

    for (int i = 0; i < 180 * 2; ++i)
    {

        if (i <= FRAMES) {
            bn::fixed intensity = bn::fixed(FRAMES - i) / FRAMES;
            bn::bg_palettes::set_fade(bn::colors::black, intensity);
            bn::sprite_palettes::set_fade(bn::colors::black, intensity);
        }
        intro_bg.set_y(intro_bg.y() + bn::fixed(0.25));   // scorrimento lento verso sinistra

        mega_bg.set_y(mega_bg.y() - bn::fixed(0.125));
        if (bn::keypad::start_pressed())
            break;
        bn::core::update();
    }
    fade_screen(true);

    // --- FADE OUT ---
    // Sfumatura dal colore originale a nero totale (intensità 1.0) in 60 frame (~1 secondo)
    //bn::regular_bg_palette_fade_to_action fade_out(intro_bg.palette(), 60, 1.0);

    //while(!fade_out.done())
    //{
    //    fade_out.update();
    //    bn::core::update();
    //}

    // Quando la funzione termina, intro_bg va fuori dallo scope e la memoria VRAM viene liberata.
}

int main()
{
    bn::core::init();

    BN_LOG("sizeof(enemy) = ", sizeof(enemy));
    BN_LOG("sizeof(boss) = ", sizeof(boss));
    BN_LOG("sizeof(bomb) = ", sizeof(bomb));
    BN_LOG("sizeof(dog) = ", sizeof(dog));
    BN_LOG("sizeof(bau) = ", sizeof(bau));
    BN_LOG("sizeof(item) = ", sizeof(item));

    g_music_on = carica_salvataggio().musica_attiva;
    if (g_music_on)
        bn::music_items::superfrog_title.play(0.25);
    show_intro_screen();

    // bn::sprite_text_generator text_generator(common::variable_8x8_sprite_font);
    bn::sprite_text_generator text_generator(round_font::round_6x6_sprite_font);
    update_text_init(&text_generator);

uint8_t  retained_keys[32] = {};
uint16_t retained_powerups = 0;
int      retained_giocatore = -1;
bool     restore_progress_after_death = false;

    //

    while (true) {

        game_start inizio = dog_selection_screen(text_generator);
        g_schema = inizio.schema;
        bool start_released = !bn::keypad::start_held();
        // Costruzione oggetti di gioco in ordine di dipendenza
        g_camera.emplace(bn::camera_ptr::create(0, 0));
        g_bau.emplace();
        g_bau_carico.emplace();
        g_enemies.emplace();
        g_bombs.emplace();
        g_snakes.emplace();
        g_items.emplace();
        g_casse.emplace();
        g_piattaforme.emplace();
        g_lava.emplace();
        g_timer.emplace();
        g_dog.emplace();

for (int i = 0; i < 32; ++i)
    g_dog->chiavi_bitmap[i] = inizio.chiavi[i];
g_dog->applica_powerup(inizio.powerups);

if (restore_progress_after_death && !inizio.nuova_partita
    && retained_giocatore == inizio.giocatore) {
    for (int i = 0; i < 32; ++i)
        g_dog->chiavi_bitmap[i] |= retained_keys[i];   // unione, non sostituzione
    g_dog->applica_powerup(retained_powerups);
}
restore_progress_after_death = false;

        g_piattaforme_mobili.emplace();
        g_healthbar.emplace();
        g_trampolini.emplace();
        g_spikes.emplace();
        g_scale.emplace();
        g_wind_fx.emplace();
        g_ostacoli_ticks = 0;
        // g_schema = 2; g_dog->run_acquisito = true;

        int arrival_door = (g_schema > 1) ? 0 : -1;
        bool game_over = false;

        while (!game_over)
        {
            // ------------------------------------------------------------
            // Caricamento dello schema corrente
            // ------------------------------------------------------------

            if (g_music_on) {
                int n = g_schema % 6;
                switch (n)
                {
                case 0:
                    bn::music_items::brimble_superfrog_world_1.play(0.25);
                    break;
                case 1:
                    bn::music_items::brimble_superfrog_world_3.play(0.25);
                    break;
                case 2:
                    bn::music_items::brimble_superfrog_world_5.play(0.25);
                    break;
                case 3:
                    bn::music_items::brimble_superfrog_world_6.play(0.25);
                    break;
                case 4:
                    bn::music_items::turrican_ii.play(0.25);
                    break;
                case 5:
                default:
                    bn::music_items::superfrog_projectf.play(0.25);
                    break;
                }
            }

            // Sfondi dello schema: parallasse (bg0, bg1), livello tile e primo piano
            bn::regular_bg_ptr bg0 = create_schema_bg0(g_schema);
            bn::regular_bg_ptr bg1 = create_schema_bg1(g_schema);
            bg0.set_priority(3);
            bg1.set_priority(3);

            lampo_init(bg0, bg1);

            bn::regular_bg_ptr foregroundfg = create_schema_foreground(g_schema);

            foregroundfg.set_priority(0);

            carica_collisione_schema(g_schema);   // PRIMA di tutto: porte/nemici/item/piattaforme ne dipendono

            static bn::unique_ptr<platform_map> plat_map;
            plat_map.reset();   // libera prima il vecchio: niente picco da 2 buffer
            plat_map.reset(new platform_map(get_schema_sprite_level_bg_item(g_schema)));

            bn::regular_bg_item item_scrivibile(
                get_schema_sprite_level_bg_item(g_schema).tiles_item(),
                get_schema_sprite_level_bg_item(g_schema).palette_item(),
                plat_map->map_item);
            bn::regular_bg_ptr foreground = item_scrivibile.create_bg(0, 0);
            foreground.set_priority(2);

            // Porte dello schema

            int n_doors = 0;
            const door_def* doorDef = get_schema_doors(g_schema, n_doors);
            item* boss_key_drop = nullptr;

            bn::vector<door*, MAX_DOORS> doors;
            for (int i = 0; i < n_doors; ++i)
                doors.push_back(new door(doorDef[i]));

            int n_oggetti_percorso = 0;
            const oggetto_percorso_def* oggetti_percorso_def =
                get_schema_oggetti_percorso(g_schema, n_oggetti_percorso);
            bn::vector<oggetto_percorso*, 8> oggetti_percorso;
            for (int i = 0; i < n_oggetti_percorso; ++i)
                oggetti_percorso.push_back(new oggetto_percorso(oggetti_percorso_def[i]));

            int n_oggetti_percorso_lineare = 0;
            const oggetto_percorso_lineare_def* oggetti_percorso_lineare_def =
                get_schema_oggetti_percorso_lineare(g_schema, n_oggetti_percorso_lineare);
            bn::vector<oggetto_percorso_lineare*, 8> oggetti_percorso_lineare;
            for (int i = 0; i < n_oggetti_percorso_lineare; i += g_difficulty_hard ? 1 : 2)
                oggetti_percorso_lineare.push_back(
                    new oggetto_percorso_lineare(oggetti_percorso_lineare_def[i]));

            int n_onde = 0;
            const onda_def* onde_def = get_schema_onde(g_schema, n_onde);
            bn::vector<onda*, 8> onde;
            for (int i = 0; i < n_onde; i += g_difficulty_hard ? 1 : 2)
                onde.push_back(new onda(onde_def[i]));

            int n_pingpong = 0;
            const pingpong_def* pingpong_defs =
                get_schema_pingpong(g_schema, n_pingpong);
            bn::vector<pingpong*, 16> pingpong_objects;
            for (int i = 0; i < n_pingpong; i += g_difficulty_hard ? 1 : 2)
                pingpong_objects.push_back(new pingpong(pingpong_defs[i], i * 20));


            bn::vector<const enemy_def*, MAX_ENEMIES> da_rinascere;

            // Il cane compare sopra la porta di arrivo
            if (arrival_door >= 0 && arrival_door < n_doors)
            {
                g_dog->chr_x = bn::fixed(doors[arrival_door]->chr_x);
                g_dog->chr_y = bn::fixed(doors[arrival_door]->chr_y);
                g_dog->chr_vx = ZERO;
                g_dog->chr_vy = ZERO;
                g_dog->invulnerability = 60;   // i nemici nascono a caso: un attimo di respiro
            }

            bool has_boss_exit = spawn_boss_schema(g_schema) && n_doors > 0;
            uint8_t boss_exit_key_id = has_boss_exit ? doorDef[n_doors - 1].id : 0;

            // Spawn nemici
            {
                int n_enemies = 0;
                const enemy_def* edefs = get_schema_enemies(g_schema, n_enemies);

                for (int i = 0; i < n_enemies; i += g_difficulty_hard ? 1 : 2) {
                    enemy* new_enemy = new enemy(edefs[i]);
                    new_enemy->def_origine = &edefs[i];
                    g_enemies->push_back(new_enemy);

                }
            }
            // Spawn serpenti
            {
                int n_snakes = 0;
                const snake_def* sdefs = get_schema_snakes(g_schema, n_snakes);

                for (int i = 0; i < n_snakes; ++i) {
                    snake* new_snake = new snake(sdefs[i]);
                    g_snakes->push_back(new_snake);
                }
            }


            // Spawn casse
            {
                int n_casse = 0;
                const cassa_def* edefs = get_schema_casse(g_schema, n_casse);

                for (int i = 0; i < n_casse; ++i) {
                    cassa* new_cassa = new cassa(edefs[i]);
                    new_cassa->def_origine = &edefs[i];
                    g_casse->push_back(new_cassa);

                }
            }
            // spawn, accanto a lava/piattaforme mobili
            {
                int n = 0;
                const scala_def* sdefs = get_schema_scale(g_schema, n);
                for (int i = 0; i < n; i++) g_scale->push_back(new scala(sdefs[i]));
            }
            // spawn spikes
            {
                int n = 0;
                const spike_def* sdefs = get_schema_spikes(g_schema, n);
                for (int i = 0; i < n; i += g_difficulty_hard ? 1 : 2)
                    g_spikes->push_back(new spike(sdefs[i]));
            }
            // Spawn oggetti
            {
                int n_items = 0;
                const item_def* defs = get_schema_items(g_schema, n_items);

                g_dog->chiavi_raccolte = 0;
                g_dog->chiavi_richieste = 0;

                for (int i = 0; i < n_items; ++i) {
                    if (defs[i].tipo == ITEM_TIPO_CHIAVE)
                    {
                        g_dog->chiavi_richieste++;
                        if (g_dog->ha_chiave(defs[i].attributo))
                        {
                            g_dog->chiavi_raccolte++;
                            continue;   // già raccolta: non riappare
                        }
                    }
                    if (defs[i].tipo == ITEM_TIPO_POWERUP && defs[i].attributo &&
                        (g_dog->powerups_bitmap & defs[i].attributo) == defs[i].attributo)
                        continue;   // già raccolto prima della morte

                    item* new_item = new item(defs[i]);
                    if (has_boss_exit && defs[i].tipo == ITEM_TIPO_CHIAVE &&
                        defs[i].attributo == boss_exit_key_id && !boss_key_drop)
                    {
                        new_item->active = false;
                        new_item->sprite->set_visible(false);
                        boss_key_drop = new_item;
                    }
                    g_items->push_back(new_item);
                }
            }
            {
                int n_piattaforme = 0;
                const piattaforma_def* pdefs = get_schema_piattaforme(g_schema, n_piattaforme);
                for (int i = 0; i < n_piattaforme; i++)
                    g_piattaforme->push_back(new piattaforma(pdefs[i], *plat_map, foreground.map()));
            }
            {
                int n_lava = 0;
                const lava_zona_def* ldefs = get_schema_lava(g_schema, n_lava);
                for (int i = 0; i < n_lava; i++)
                    g_lava->push_back(new lava_zona(ldefs[i], *plat_map, foreground.map()));
            }
            {
                int n = 0;
                const piattaforma_mobile_def* defs = get_schema_piattaforme_mobili(g_schema, n);
                for (int i = 0; i < n; i++)
                    g_piattaforme_mobili->push_back(new piattaforma_mobile(defs[i]));
            }
            {
                int n = 0;
                const trampolino_def* defs = get_schema_trampolini(g_schema, n);
                for (int i = 0; i < n; i++)
                    g_trampolini->push_back(new trampolino(defs[i]));
            }

            update_text_clear();
            g_dog->show_str(bn::format<32>("vediamo lo schema {}", g_schema));

            update_camera(bg0, bg1, foreground, foregroundfg);

            // ------------------------------------------------------------
            // Loop dello schema: termina quando il cane usa una porta
            // ------------------------------------------------------------
            const door_def* used_door = nullptr;


            if (g_boss.has_value())
            {
                if (g_healthbar->obj_target == &*g_boss)
                {
                    g_healthbar->obj_target = nullptr;
                    g_healthbar->ticks = 0;
                    g_healthbar->sprite->set_visible(false);
                }
            }
            // Un frame di gioco (senza bn::core::update)
            auto game_step = [&]()
                {
                    ++g_ostacoli_ticks;
                    for (piattaforma* p : *g_piattaforme)
                        p->update();

                    for (piattaforma_mobile* pm : *g_piattaforme_mobili)
                        pm->muovi();

                    for (piattaforma_mobile* pm : *g_piattaforme_mobili)
                        pm->trasporta_se_agganciato();

                    wind_update();
                    g_wind_fx->update();
                    g_dog->update();
                    for (oggetto_percorso* oggetto : oggetti_percorso)
                        oggetto->update();
                    for (oggetto_percorso_lineare* oggetto : oggetti_percorso_lineare)
                        oggetto->update();
                    for (onda* gruppo : onde)
                        gruppo->update();
                    for (pingpong* oggetto : pingpong_objects)
                        oggetto->update();
                    for (int i = g_bombs->size() - 1; i >= 0; --i)
                    {
                        bomb* projectile = (*g_bombs)[i];
                        projectile->update();
                        if (projectile->finished)
                        {
                            delete projectile;
                            g_bombs->erase(g_bombs->begin() + i);
                        }
                    }
                    for (trampolino* t : *g_trampolini)
                        t->update();
                    for (cassa* e : *g_casse)
                        e->update();
                    for (enemy* e : *g_enemies)
                        e->update();
                    for (snake* s : *g_snakes)
                        s->update();
                    for (spike* s : *g_spikes)
                        s->update();
                    g_healthbar->update();


                    for (int i = g_snakes->size() - 1; i >= 0; --i)
                    {
                        snake* s = (*g_snakes)[i];
                        if (s->distrutto)
                        {
                            delete s;
                            g_snakes->erase(g_snakes->begin() + i);
                        }
                    }

                    for (int i = g_enemies->size() - 1; i >= 0; --i)
                    {
                        enemy* e = (*g_enemies)[i];
                        if (e->distrutto)
                        {
                            if ((e->attributo & enemy_attr::ATTR_RESPAWN) && e->def_origine && !da_rinascere.full())
                                da_rinascere.push_back(e->def_origine);   // tornerà quando dog si allontana
                            if (g_healthbar->obj_target == e) {
                                g_healthbar->obj_target = nullptr;
                                g_healthbar->ticks = 0;
                                g_healthbar->sprite->set_visible(false);
                            }
                            for (piattaforma_mobile* pm : *g_piattaforme_mobili)
                                if (pm->nemico_agganciato == e) pm->nemico_agganciato = nullptr;
                            delete e;
                            g_enemies->erase(g_enemies->begin() + i);
                        }
                    }

                    // Respawn: quando il punto di nascita è fuori portata da dog
                    for (int i = da_rinascere.size() - 1; i >= 0; --i)
                    {
                        const enemy_def* d = da_rinascere[i];
                        if (!g_enemies->full() &&
                            bn::abs(bn::fixed(d->x) - g_dog->chr_x) > ENEMY_RESPAWN_RANGE_X)
                        {
                            enemy* nuovo = new enemy(*d);
                            nuovo->def_origine = d;
                            g_enemies->push_back(nuovo);
                            da_rinascere.erase(da_rinascere.begin() + i);
                        }
                    }

                    for (piattaforma_mobile* pm : *g_piattaforme_mobili)
                        pm->verifica_nuovo_aggancio();

                    for (scala* s : *g_scale) {
                        s->aggiorna(*g_dog);
                        for (enemy* e : *g_enemies) s->aggiorna(*e);
                    }

                    g_dog->update_animations();

                    g_bau->update();
                    g_bau_carico->update();

                    lampo_update();

                    if (g_boss.has_value())
                    {
                        g_boss->update();
                        if (g_boss->distrutto)
                        {
                            if (boss_key_drop)
                            {
                                boss_key_drop->drop_at(g_boss->chr_x, g_boss->chr_y, true);
                                boss_key_drop = nullptr;
                            }
                            if (g_healthbar->obj_target == &*g_boss)
                            {
                                g_healthbar->obj_target = nullptr;
                                g_healthbar->ticks = 0;
                                g_healthbar->sprite->set_visible(false);
                            }
                            g_boss.reset();
                        }
                    }

                    for (item* e : *g_items)
                        e->update();
                    for (door* d : doors)
                        if (d->update())
                            used_door = &d->info();
                    for (lava_zona* z : *g_lava)
                        z->update();

                    for (int i = g_piattaforme_mobili->size() - 1; i >= 0; --i) {
                        if ((*g_piattaforme_mobili)[i]->distrutta)
                        {
                            delete (*g_piattaforme_mobili)[i];
                            g_piattaforme_mobili->erase(g_piattaforme_mobili->begin() + i);
                        }
                    }
                    update_camera(bg0, bg1, foreground, foregroundfg);

                    update_text_tick();
                    hud_update();


                };

            // Fade-in a gioco attivo: gli sprite prendono la posizione giusta
            // (nel costruttore sono tutti creati nello stesso punto)
            if (arrival_door >= 0)
                fade_screen(false, game_step);

            while (!used_door && !game_over)
            {
                if (!start_released && !bn::keypad::start_held())
                    start_released = true;
                else if (start_released && bn::keypad::start_pressed())
                {
                    if (pause_game(text_generator, oggetti_percorso_lineare, onde))
                        game_over = true;
                }

                game_step();
                if (g_powerup_pending)
                {
                    powerup_freeze(text_generator);
                    g_powerup_pending = 0;
                }
                else
                    bn::core::update();

                static int cpu_log_ticks = 0;
                if (++cpu_log_ticks >= 60)
                {
                    cpu_log_ticks = 0;
                    int cpu_usage_percent =
                        (bn::core::last_cpu_usage() * bn::fixed(100)).integer();
                    int vblank_usage_percent =
                        (bn::core::last_vblank_usage() * bn::fixed(100)).integer();
                    BN_LOG("CPU usage: ", cpu_usage_percent,
                        "% (", bn::core::last_cpu_ticks(),
                        " ticks), VBlank usage: ", vblank_usage_percent,
                        "% (", bn::core::last_vblank_ticks(), " ticks)");
                }

                if (g_dog->life <= 0)
                    game_over = true;

            }

            // ------------------------------------------------------------
            // Transizione verso lo schema di destinazione
            // ------------------------------------------------------------

            if (game_over)
                fade_screen_except_dog(true, text_generator);
            else
                fade_screen(true);

            delete_all(*g_bombs,
                *g_enemies,
                *g_items,
                *g_snakes,
                doors,
                oggetti_percorso,
                oggetti_percorso_lineare,
                onde,
                pingpong_objects,
                *g_trampolini,
                *g_casse,
                *g_scale,
                *g_piattaforme,
                *g_piattaforme_mobili,
                *g_lava,
                *g_spikes);

            // eventuale bau in volo
            g_bau->ticks = 0;
            g_bau->sprite.set_visible(false);

            g_bau_carico->ticks = 0;
            g_bau_carico->sprite.set_visible(false);

            if (game_over)
                break;   // bg0, bg1, foreground... vengono distrutti qui
            g_schema = used_door->dest_schema;
            arrival_door = used_door->dest_door;

            if (inizio.giocatore != GIOCATORE_OSPITE)
                salva_progresso_giocatore(inizio.giocatore, g_schema,
                    g_dog->chiavi_bitmap, g_dog->powerups_bitmap);
            // foreground e foregroundfg vengono distrutti a fine iterazione e ricreati sopra
        }
        // --- teardown partita ---
        hud_reset();
        update_text_clear();
        g_shake_ticks = 0;

        if (game_over) {
            for (int i = 0; i < 32; ++i)
                retained_keys[i] = g_dog->chiavi_bitmap[i];
            retained_powerups = g_dog->powerups_bitmap;
            retained_giocatore = inizio.giocatore;
            restore_progress_after_death = true;
        }

        // ordine inverso rispetto alla creazione; la camera per ultima
        // perché gli sprite ne tengono un riferimento
        // ordine inverso rispetto alla creazione; la camera per ultima
        // perché gli sprite ne tengono un riferimento

        reset_all(g_boss,
            g_healthbar,
            g_trampolini,          // spostato: prima della camera
            g_casse,
            g_piattaforme_mobili,
            g_dog,
            g_timer,
            g_lava,
            g_spikes,
            g_piattaforme,
            g_items,
            g_snakes,
            g_bombs,
            g_enemies,
            g_bau_carico,
            g_bau,
            g_wind_fx,
            g_camera);
        // toglie il nero lasciato dal fade
        bn::bg_palettes::set_fade_intensity(0);
        bn::sprite_palettes::set_fade_intensity(0);
    }
}