#include "nebulacore.h"

#include <time.h>

static void menu_touch(GameState *state) {
    state->menu_idle_time = 0.0f;
}

static bool konami_matches_step(int step, SDL_Scancode code) {
    switch (step) {
        case 0: case 1: return code == SDL_SCANCODE_UP || code == SDL_SCANCODE_W;
        case 2: case 3: return code == SDL_SCANCODE_DOWN || code == SDL_SCANCODE_S;
        case 4: case 6: return code == SDL_SCANCODE_LEFT || code == SDL_SCANCODE_A;
        case 5: case 7: return code == SDL_SCANCODE_RIGHT || code == SDL_SCANCODE_D;
        case 8: return code == SDL_SCANCODE_B;
        case 9: return code == SDL_SCANCODE_A;
        default: return false;
    }
}

static void feed_konami(GameState *state, SDL_Scancode code) {
    const int total = 10;
    if (konami_matches_step(state->konami_progress, code)) {
        state->konami_progress += 1;
        if (state->konami_progress >= total) {
            unlock_everything(state);
            state->konami_progress = 0;
        }
        return;
    }
    state->konami_progress = konami_matches_step(0, code) ? 1 : 0;
}

static void activate_menu_item(GameState *state) {
    play_sound_effect(state, SFX_MENU_CONFIRM, 0.50f);

    switch (state->menu_index) {
        case 0:
            begin_run(state, false);
            break;
        case 1:
            state->garage_tab = GARAGE_TAB_SHIPS;
            state->garage_ship_index = (int) state->selected_ship;
            state->menu_panel = MENU_PANEL_GARAGE;
            break;
        case 2:
            change_difficulty(state, 1);
            break;
        case 3:
            change_language(state, 1);
            break;
        case 4:
            state->menu_panel = MENU_PANEL_RECORDS;
            break;
        case 5:
            state->menu_panel = MENU_PANEL_ACHIEVEMENTS;
            break;
        default:
            break;
    }
}

static void handle_keydown(GameState *state, SDL_Scancode code) {
    if (state->attract_mode) {
        if (code == SDL_SCANCODE_ESCAPE) {
            state->running = false;
            return;
        }
        if (code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_SPACE || code == SDL_SCANCODE_Z) {
            begin_run(state, false);
            return;
        }
        go_to_menu(state);
        return;
    }

    if (GameState_get_status(state) == STATUS_MENU && state->menu_panel == MENU_PANEL_MAIN) {
        feed_konami(state, code);
    }

    switch (code) {
        case SDL_SCANCODE_ESCAPE:
            if (GameState_get_status(state) == STATUS_MENU && state->menu_panel != MENU_PANEL_MAIN) {
                state->menu_panel = MENU_PANEL_MAIN;
                menu_touch(state);
            } else {
                state->running = false;
            }
            break;
        case SDL_SCANCODE_P:
            if (GameState_get_status(state) == STATUS_PLAYING || GameState_get_status(state) == STATUS_PAUSED) {
                GameState_set_status(state, GameState_get_status(state) == STATUS_PAUSED ? STATUS_PLAYING : STATUS_PAUSED);
            }
            break;
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_A:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                if (state->menu_panel == MENU_PANEL_MAIN) {
                    if (state->menu_index == 2) {
                        change_difficulty(state, -1);
                    } else if (state->menu_index == 3) {
                        change_language(state, -1);
                    }
                } else if (state->menu_panel == MENU_PANEL_GARAGE) {
                    garage_switch_tab(state, -1);
                } else {
                    state->menu_panel = MENU_PANEL_MAIN;
                }
            } else {
                state->input.left = true;
            }
            break;
        case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_D:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                if (state->menu_panel == MENU_PANEL_MAIN) {
                    if (state->menu_index == 2) {
                        change_difficulty(state, 1);
                    } else if (state->menu_index == 3) {
                        change_language(state, 1);
                    }
                } else if (state->menu_panel == MENU_PANEL_GARAGE) {
                    garage_switch_tab(state, 1);
                } else {
                    state->menu_panel = MENU_PANEL_MAIN;
                }
            } else {
                state->input.right = true;
            }
            break;
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_W:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                if (state->menu_panel == MENU_PANEL_MAIN) {
                    int next = (state->menu_index + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;

                    if (next != state->menu_index) {
                        state->menu_index = next;
                        play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
                    }
                } else if (state->menu_panel == MENU_PANEL_GARAGE) {
                    garage_move(state, -1);
                }
            } else {
                state->input.up = true;
            }
            break;
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_S:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                if (state->menu_panel == MENU_PANEL_MAIN) {
                    int next = (state->menu_index + 1) % MENU_ITEM_COUNT;

                    if (next != state->menu_index) {
                        state->menu_index = next;
                        play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
                    }
                } else if (state->menu_panel == MENU_PANEL_GARAGE) {
                    garage_move(state, 1);
                }
            } else {
                state->input.down = true;
            }
            break;
        case SDL_SCANCODE_SPACE:
        case SDL_SCANCODE_Z:
            state->input.fire = true;
            break;
        case SDL_SCANCODE_C:
        case SDL_SCANCODE_LCTRL:
        case SDL_SCANCODE_RCTRL:
            if (GameState_get_status(state) != STATUS_MENU) {
                state->input.focus = true;
            }
            break;
        case SDL_SCANCODE_L:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                change_language(state, 1);
            }
            break;
        case SDL_SCANCODE_LSHIFT:
            trigger_dodge(state);
            break;
        case SDL_SCANCODE_X:
            use_burst(state);
            break;
        case SDL_SCANCODE_RETURN:
            if (GameState_get_status(state) == STATUS_MENU) {
                menu_touch(state);
                if (state->menu_panel == MENU_PANEL_MAIN) {
                    activate_menu_item(state);
                } else if (state->menu_panel == MENU_PANEL_GARAGE) {
                    garage_activate(state);
                } else {
                    play_sound_effect(state, SFX_MENU_CONFIRM, 0.46f);
                    state->menu_panel = MENU_PANEL_MAIN;
                }
            } else if (GameState_get_status(state) == STATUS_GAME_OVER) {
                play_sound_effect(state, SFX_MENU_CONFIRM, 0.46f);
                begin_run(state, false);
            } else if (GameState_get_status(state) == STATUS_VICTORY) {
                play_sound_effect(state, SFX_MENU_CONFIRM, 0.46f);
                go_to_menu(state);
            }
            break;
        case SDL_SCANCODE_1:
        case SDL_SCANCODE_2:
        case SDL_SCANCODE_3:
            if (GameState_get_status(state) == STATUS_SELECTION) {
                int index = code == SDL_SCANCODE_1 ? 0 : (code == SDL_SCANCODE_2 ? 1 : 2);
                if (index < state->selection_count) {
                    apply_upgrade(state, state->selection[index]);
                }
            }
            break;
        default:
            break;
    }
}

static void handle_keyup(GameState *state, SDL_Scancode code) {
    switch (code) {
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_A:
            state->input.left = false;
            break;
        case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_D:
            state->input.right = false;
            break;
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_W:
            state->input.up = false;
            break;
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_S:
            state->input.down = false;
            break;
        case SDL_SCANCODE_SPACE:
        case SDL_SCANCODE_Z:
            state->input.fire = false;
            break;
        case SDL_SCANCODE_C:
        case SDL_SCANCODE_LCTRL:
        case SDL_SCANCODE_RCTRL:
            state->input.focus = false;
            break;
        default:
            break;
    }
}

static bool parse_options(int argc, char **argv, ProgramOptions *options) {
    memset(options, 0, sizeof(*options));

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--smoke-test") == 0) {
            options->hidden = true;
            options->frame_limit = 240;
            options->autostart = true;
        } else if (strcmp(argv[i], "--hidden") == 0) {
            options->hidden = true;
        } else if (strcmp(argv[i], "--autostart") == 0) {
            options->autostart = true;
        } else if (strcmp(argv[i], "--frames") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "--frames requires a value\n");
                return false;
            }
            options->frame_limit = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--inspect-view") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "--inspect-view requires a value\n");
                return false;
            }
            snprintf(options->inspect_view, sizeof(options->inspect_view), "%s", argv[++i]);
        } else if (strcmp(argv[i], "--screenshot") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "--screenshot requires a path\n");
                return false;
            }
            snprintf(options->screenshot_path, sizeof(options->screenshot_path), "%s", argv[++i]);
            options->hidden = true;
            if (options->frame_limit == 0) options->frame_limit = 2;
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("NebulaCore options:\n");
            printf("  --smoke-test        hidden window, auto start, 240 frames\n");
            printf("  --hidden            create a hidden window\n");
            printf("  --autostart         start a run immediately\n");
            printf("  --frames N          exit after N logic frames\n");
            printf("  --inspect-view ID   jump to a fixed UI state for screenshots\n");
            printf("  --screenshot PATH   render once, save PNG, exit\n");
            return false;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return false;
        }
    }

    return true;
}

static bool apply_inspect_view(GameState *state, const ProgramOptions *options) {
    const char *view = options->inspect_view;

    if (view[0] == '\0') {
        return true;
    }

    if (strcmp(view, "main") == 0) {
        go_to_menu(state);
        state->menu_idle_time = -1000.0f;
        state->menu_index = 2;
        return true;
    }
    if (strcmp(view, "garage-ships") == 0) {
        go_to_menu(state);
        state->menu_idle_time = -1000.0f;
        state->menu_panel = MENU_PANEL_GARAGE;
        state->garage_tab = GARAGE_TAB_SHIPS;
        state->garage_ship_index = SHIP_PRISM;
        return true;
    }
    if (strcmp(view, "garage-upgrades") == 0) {
        go_to_menu(state);
        state->menu_idle_time = -1000.0f;
        state->menu_panel = MENU_PANEL_GARAGE;
        state->garage_tab = GARAGE_TAB_UPGRADES;
        state->garage_upgrade_index = HANGAR_SALVAGE_GRID;
        return true;
    }
    if (strcmp(view, "records") == 0) {
        go_to_menu(state);
        state->menu_idle_time = -1000.0f;
        state->menu_panel = MENU_PANEL_RECORDS;
        return true;
    }
    if (strcmp(view, "achievements") == 0) {
        go_to_menu(state);
        state->menu_idle_time = -1000.0f;
        state->menu_panel = MENU_PANEL_ACHIEVEMENTS;
        return true;
    }
    if (strcmp(view, "selection") == 0) {
        begin_run(state, false);
        GameState_set_status(state, STATUS_SELECTION);
        state->selection_special = false;
        state->selection_count = 3;
        state->selection[0] = NORMAL_UPGRADES[UPGRADE_CONTINUOUS_LASER];
        state->selection[1] = NORMAL_UPGRADES[UPGRADE_ELECTRIC_CHAIN];
        state->selection[2] = NORMAL_UPGRADES[UPGRADE_PLASMA_MIRROR];
        memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
        memset(state->player_bullets, 0, sizeof(state->player_bullets));
        memset(state->fragments, 0, sizeof(state->fragments));
        return true;
    }
    if (strcmp(view, "pause") == 0) {
        begin_run(state, false);
        GameState_set_status(state, STATUS_PAUSED);
        return true;
    }
    if (strcmp(view, "gameover") == 0) {
        begin_run(state, false);
        state->score = 58230;
        state->best_combo = 17;
        state->run_time = 183.0f;
        state->run_credits_earned = 46;
        state->new_record = true;
        GameState_set_status(state, STATUS_GAME_OVER);
        return true;
    }
    if (strcmp(view, "victory") == 0) {
        begin_run(state, false);
        state->score = 128940;
        state->best_combo = 29;
        state->run_time = 412.0f;
        state->run_credits_earned = 91;
        state->new_record = true;
        GameState_set_status(state, STATUS_VICTORY);
        return true;
    }

    fprintf(stderr, "Unknown inspect view: %s\n", view);
    return false;
}

static bool initialize_game(GameState *state, const ProgramOptions *options) {
    memset(state, 0, sizeof(*state));
    state->running = true;
    GameState_set_status(state, STATUS_MENU);
    state->current_language = LANGUAGE_PT_BR;
    state->menu_panel = MENU_PANEL_MAIN;
    state->menu_index = 0;
    state->difficulty_index = 1;
    state->frame_limit = options->frame_limit;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    if (!initialize_paths(state)) {
        return false;
    }

    if (!load_languages(state)) {
        fprintf(stderr, "Failed to load language catalogs.\n");
        return false;
    }

    load_profile_state(state);
    state->player = make_player(state);

    state->window = SDL_CreateWindow(
        "NebulaCore",
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        options->hidden ? SDL_WINDOW_HIDDEN : 0
    );
    if (state->window == NULL) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    state->renderer = SDL_CreateRenderer(state->window, NULL);
    if (state->renderer == NULL) {
        state->renderer = SDL_CreateRenderer(state->window, "software");
    }
    if (state->renderer == NULL) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_SetRenderDrawBlendMode(state->renderer, SDL_BLENDMODE_BLEND);

    if (!load_resources(state)) {
        return false;
    }
    if (!init_audio(state)) {
        return false;
    }

    if (options->autostart) {
        begin_run(state, false);
    }
    if (!apply_inspect_view(state, options)) {
        return false;
    }
    sync_music(state);

    return true;
}

static void shutdown_game(GameState *state) {
    shutdown_audio(state);
    destroy_resources(state);
    if (state->renderer != NULL) {
        SDL_DestroyRenderer(state->renderer);
        state->renderer = NULL;
    }
    if (state->window != NULL) {
        SDL_DestroyWindow(state->window);
        state->window = NULL;
    }
    SDL_Quit();
}

int main(int argc, char **argv) {
    ProgramOptions options;
    GameState state;
    Uint64 last_ticks;
    float accumulator = 0.0f;

    srand((unsigned int) time(NULL));

    if (!parse_options(argc, argv, &options)) {
        return argc > 1 ? 1 : 0;
    }
    if (!initialize_game(&state, &options)) {
        shutdown_game(&state);
        return 1;
    }

    last_ticks = SDL_GetTicks();
    while (state.running) {
        SDL_Event event;
        Uint64 now = SDL_GetTicks();
        float delta = (float) (now - last_ticks) / 1000.0f;

        if (delta > 0.05f) {
            delta = 0.05f;
        }
        last_ticks = now;
        accumulator += delta;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                state.running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                handle_keydown(&state, event.key.scancode);
            } else if (event.type == SDL_EVENT_KEY_UP) {
                handle_keyup(&state, event.key.scancode);
            }
        }

        while (accumulator >= FIXED_STEP) {
            update_game(&state, FIXED_STEP);
            state.frame_counter += 1;
            accumulator -= FIXED_STEP;

            if (state.frame_limit > 0 && state.frame_counter >= state.frame_limit) {
                state.running = false;
                break;
            }
        }

        render_game(&state);

        if (options.screenshot_path[0] != '\0' && state.frame_counter >= 1) {
            SDL_Surface *snap = SDL_RenderReadPixels(state.renderer, NULL);
            if (snap == NULL) {
                fprintf(stderr, "SDL_RenderReadPixels failed: %s\n", SDL_GetError());
            } else {
                if (!IMG_SavePNG(snap, options.screenshot_path)) {
                    fprintf(stderr, "IMG_SavePNG failed: %s\n", SDL_GetError());
                } else {
                    printf("screenshot saved to %s\n", options.screenshot_path);
                }
                SDL_DestroySurface(snap);
            }
            state.running = false;
        }

        SDL_Delay(4);
    }

    shutdown_game(&state);
    return 0;
}
