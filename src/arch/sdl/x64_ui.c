/*
 * x64_ui.c - Implementation of the C64-specific part of the UI.
 *
 * Written by
 *  Hannu Nuotio <hannu.nuotio@tut.fi>
 *  Marco van den Heuvel <blackystardust68@yahoo.com>
 *
 * This file is part of VICE, the Versatile Commodore Emulator.
 * See README for copyright notice.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA
 *  02111-1307  USA.
 *
 */

#include "vice.h"

#include <stdio.h>
#include <stdlib.h>

#include "debug.h"
#include "c64mem.h"
#include "menu_c64_common_expansions.h"
#include "menu_c64cart.h"
#include "menu_c64hw.h"
#include "menu_common.h"
#include "menu_debug.h"
#include "menu_drive.h"
#include "menu_ethernet.h"
#include "menu_ethernetcart.h"
#include "menu_ffmpeg.h"
#include "menu_help.h"
#include "menu_jam.h"
#include "menu_joyport.h"
#include "menu_midi.h"
#include "menu_monitor.h"
#include "menu_network.h"
#include "menu_printer.h"
#include "menu_reset.h"
#include "menu_sampler.h"
#include "menu_screenshot.h"
#include "menu_settings.h"
#include "menu_sid.h"
#include "menu_snapshot.h"
#include "menu_sound.h"
#include "menu_speed.h"
#include "menu_tape.h"
#include "menu_video.h"
#include "ui.h"
#include "uimenu.h"
#include "vkbd.h"

static const ui_menu_entry_t x64_main_menu[] = {
    { "Autostart image",
      MENU_ENTRY_DIALOG,
      autostart_callback,
      NULL },
    { "Drive",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)drive_menu },
    { "Tape",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)tape_menu },
    { "Cartridge",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)c64cart_menu },
    { "Printer",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)printer_iec_menu },
    { "Machine settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)c64_hardware_menu },
    { "Video settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)c64_video_menu },
    { "Sound settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)sound_output_menu },
    { "Sampler settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)sampler_menu },
    { "Snapshot",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)snapshot_menu },
    { "Screenshot",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)screenshot_vic_vicii_vdc_menu },
    { "Speed settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)speed_menu },
    { "Reset",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)reset_menu },
    { "Action on CPU JAM",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)jam_menu },
#ifdef HAVE_NETWORK
    { "Network",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)network_menu },
#endif
    { "Pause",
      MENU_ENTRY_OTHER,
      pause_callback,
      NULL },
    { "Monitor",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)monitor_menu },
    { "Virtual keyboard",
      MENU_ENTRY_OTHER,
      vkbd_callback,
      NULL },
    { "Statusbar",
      MENU_ENTRY_OTHER,
      statusbar_callback,
      NULL },
#ifdef DEBUG
    { "Debug",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)debug_menu },
#endif
    { "Help",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)help_menu },
    { "Settings management",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)settings_manager_menu },
    { "Quit emulator",
      MENU_ENTRY_OTHER,
      quit_callback,
      NULL },
    SDL_MENU_LIST_END
};

#ifdef RETROFW
/* ------------------------------------------------------------------------
   RetroFW handheld quick menu: the things you need while playing, one
   button away. The complete VICE menu is still available as "All settings".
   ------------------------------------------------------------------------ */
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include "archdep.h"
#include "attach.h"
#include "autostart.h"
#include "joy.h"
#include "lib.h"
#include "machine.h"
#include "resources.h"
#include "uiapi.h"
#include "uifilereq.h"
#include "util.h"
#include "snapshot.h"
#include "log.h"
#include "tape.h"
#include <stdio.h>

#define QM_MAX_DISKS 16

static char *qm_game = NULL;                 /* name used for save states */
static char *qm_disks[QM_MAX_DISKS];         /* disks of the current game */
static int qm_disk_count = 0, qm_disk_cur = 0;

static int qm_is_disk(const char *name)
{
    const char *e = strrchr(name, '.');
    static const char *ext[] = { ".d64", ".g64", ".d71", ".d81", ".x64", ".p64", ".d80", ".d82", ".g41", NULL };
    int i;

    if (e == NULL) {
        return 0;
    }
    for (i = 0; ext[i]; i++) {
        if (!strcasecmp(e, ext[i])) {
            return 1;
        }
    }
    return 0;
}

static int qm_cmp(const void *a, const void *b)
{
    return strcmp(*(char * const *)a, *(char * const *)b);
}

static void qm_clear_disks(void)
{
    int i;
    for (i = 0; i < qm_disk_count; i++) {
        lib_free(qm_disks[i]);
    }
    qm_disk_count = qm_disk_cur = 0;
}

/* The other disks of a multi-disk game: files in the same folder with the
   same extension whose name differs in exactly one character
   ("Game (Disk 1).d64" / "Game (Disk 2).d64", "game_a.d64" / "game_b.d64"). */
static void qm_find_disks(const char *path)
{
    char *dir, *base;
    const char *slash = strrchr(path, '/');
    DIR *d;
    struct dirent *de;
    size_t blen;

    qm_clear_disks();
    if (!qm_is_disk(path) || slash == NULL) {
        return;
    }
    dir = lib_malloc(slash - path + 1);
    memcpy(dir, path, slash - path);
    dir[slash - path] = '\0';
    base = lib_stralloc(slash + 1);
    blen = strlen(base);

    d = opendir(dir);
    if (d != NULL) {
        while ((de = readdir(d)) != NULL && qm_disk_count < QM_MAX_DISKS) {
            size_t i, diff = 0;
            if (strlen(de->d_name) != blen) {
                continue;
            }
            for (i = 0; i < blen && diff < 2; i++) {
                if (de->d_name[i] != base[i]) {
                    diff++;
                }
            }
            if (diff <= 1 && qm_is_disk(de->d_name)) {
                qm_disks[qm_disk_count++] = util_concat(dir, "/", de->d_name, NULL);
            }
        }
        closedir(d);
    }
    qsort(qm_disks, qm_disk_count, sizeof(char *), qm_cmp);
    for (qm_disk_cur = 0; qm_disk_cur < qm_disk_count; qm_disk_cur++) {
        if (!strcmp(qm_disks[qm_disk_cur], path)) {
            break;
        }
    }
    if (qm_disk_cur == qm_disk_count) {
        qm_disk_cur = 0;
    }
    lib_free(dir);
    lib_free(base);
}

static void bm_load(void);

static void qm_set_game(const char *path)
{
    const char *slash = strrchr(path, '/');
    char *dot;

    lib_free(qm_game);
    qm_game = lib_stralloc(slash ? slash + 1 : path);
    dot = strrchr(qm_game, '.');
    if (dot != NULL) {
        *dot = '\0';
    }
    bm_load();                  /* this game's button mapping */
}

/* State file for the current game: <emulator>/saves/<game>.vsf. The game
   name is made safe for the FAT file system of the SD card (no : ? * etc). */
static char *qm_state_file(void)
{
    char *dir = util_concat(archdep_boot_path(), "/saves", NULL);
    char *game = lib_stralloc(qm_game ? qm_game : "snapshot");
    char *p, *name;

    for (p = game; *p; p++) {
        if (strchr("\\/:*?\"<>|", *p) || (unsigned char)*p < 32) {
            *p = '_';
        }
    }
    mkdir(dir, 0755);
    name = util_concat(dir, "/", game, ".vsf", NULL);
    lib_free(game);
    lib_free(dir);
    return name;
}

/* ------------------------------------------------------------------------
   Per-game button mapping (Quick menu > Button mapping).
   Each handheld button can keep its normal role ("default"), do nothing,
   act as a joystick direction/fire, or press a C64 key. Saved for every
   game as <emulator>/saves/<game>.map.
   ------------------------------------------------------------------------ */
#include "keyboard.h"
#include "joystick.h"

enum { BM_DEFAULT, BM_NONE, BM_JOY, BM_KEY };

typedef struct {
    const char *name;
    int type;
    int a, b;            /* BM_JOY: bit; BM_KEY: row, column */
} bm_value_t;

static const bm_value_t bm_values[] = {
    { "default", BM_DEFAULT, 0, 0 },
    { "none", BM_NONE, 0, 0 },
    { "joy fire", BM_JOY, 16, 0 },
    { "joy up", BM_JOY, 1, 0 },
    { "joy down", BM_JOY, 2, 0 },
    { "joy left", BM_JOY, 4, 0 },
    { "joy right", BM_JOY, 8, 0 },
    { "SPACE", BM_KEY, 7, 4 }, { "RETURN", BM_KEY, 0, 1 }, { "RUN/STOP", BM_KEY, 7, 7 },
    { "F1", BM_KEY, 0, 4 }, { "F3", BM_KEY, 0, 5 }, { "F5", BM_KEY, 0, 6 }, { "F7", BM_KEY, 0, 3 },
    { "CRSR DOWN", BM_KEY, 0, 7 }, { "CRSR RIGHT", BM_KEY, 0, 2 },
    { "SHIFT", BM_KEY, 1, 7 }, { "R-SHIFT", BM_KEY, 6, 4 }, { "C=", BM_KEY, 7, 5 }, { "CTRL", BM_KEY, 7, 2 },
    { "DEL", BM_KEY, 0, 0 }, { "HOME", BM_KEY, 6, 3 },
    { "A", BM_KEY, 1, 2 }, { "B", BM_KEY, 3, 4 }, { "C", BM_KEY, 2, 4 }, { "D", BM_KEY, 2, 2 },
    { "E", BM_KEY, 1, 6 }, { "F", BM_KEY, 2, 5 }, { "G", BM_KEY, 3, 2 }, { "H", BM_KEY, 3, 5 },
    { "I", BM_KEY, 4, 1 }, { "J", BM_KEY, 4, 2 }, { "K", BM_KEY, 4, 5 }, { "L", BM_KEY, 5, 2 },
    { "M", BM_KEY, 4, 4 }, { "N", BM_KEY, 4, 7 }, { "O", BM_KEY, 4, 6 }, { "P", BM_KEY, 5, 1 },
    { "Q", BM_KEY, 7, 6 }, { "R", BM_KEY, 2, 1 }, { "S", BM_KEY, 1, 5 }, { "T", BM_KEY, 2, 6 },
    { "U", BM_KEY, 3, 6 }, { "V", BM_KEY, 3, 7 }, { "W", BM_KEY, 1, 1 }, { "X", BM_KEY, 2, 7 },
    { "Y", BM_KEY, 3, 1 }, { "Z", BM_KEY, 1, 4 },
    { "0", BM_KEY, 4, 3 }, { "1", BM_KEY, 7, 0 }, { "2", BM_KEY, 7, 3 }, { "3", BM_KEY, 1, 0 },
    { "4", BM_KEY, 1, 3 }, { "5", BM_KEY, 2, 0 }, { "6", BM_KEY, 2, 3 }, { "7", BM_KEY, 3, 0 },
    { "8", BM_KEY, 3, 3 }, { "9", BM_KEY, 4, 0 },
    { "+", BM_KEY, 5, 0 }, { "-", BM_KEY, 5, 3 }, { ".", BM_KEY, 5, 4 }, { ",", BM_KEY, 5, 7 },
    { ":", BM_KEY, 5, 5 }, { ";", BM_KEY, 6, 2 }, { "=", BM_KEY, 6, 5 }, { "*", BM_KEY, 6, 1 },
    { "/", BM_KEY, 6, 7 }, { "@", BM_KEY, 5, 6 }, { "<-", BM_KEY, 7, 1 }, { "^", BM_KEY, 6, 6 },
};
#define BM_NUM_VALUES ((int)(sizeof(bm_values) / sizeof(bm_values[0])))

#define BM_NUM_BUTTONS 10
static const char *bm_button_names[BM_NUM_BUTTONS] = {
    "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R"
};
static const SDLKey bm_button_keys[BM_NUM_BUTTONS] = {
    SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT,
    SDLK_LCTRL, SDLK_LALT, SDLK_SPACE, SDLK_LSHIFT, SDLK_TAB, SDLK_BACKSPACE
};

static int bm_map[BM_NUM_BUTTONS];           /* index into bm_values */
static int bm_held[BM_NUM_BUTTONS];          /* value applied at press, -1 if none */
static int bm_held_port[BM_NUM_BUTTONS];

static int bm_joyport(void)
{
    int port2 = 0;
    resources_get_int("JoyDevice2", &port2);
    return port2 ? 2 : 1;
}

/* Called by the keyboard driver for every key press/release while playing.
   Returns 1 when the key was handled by a mapping. */
int retrofw_button_event(int key, int pressed)
{
    int b;
    const bm_value_t *v;

    for (b = 0; b < BM_NUM_BUTTONS; b++) {
        if ((int)bm_button_keys[b] == key) {
            break;
        }
    }
    if (b == BM_NUM_BUTTONS) {
        return 0;
    }
#ifdef RETROFW_SELFTEST
    fprintf(stderr, "[bm] button %d %s map=%d held=%d\n", b, pressed ? "down" : "up", bm_map[b], bm_held[b]);
#endif
    if (pressed) {
        if (bm_map[b] == 0) {
            bm_held[b] = -1;
            return 0;                    /* default: normal handling */
        }
        bm_held[b] = bm_map[b];
        bm_held_port[b] = bm_joyport();
        v = &bm_values[bm_map[b]];
        if (v->type == BM_JOY) {
            joystick_set_value_or(bm_held_port[b], (BYTE)v->a);
        } else if (v->type == BM_KEY) {
            keyboard_set_keyarr(v->a, v->b, 1);
        }
        return 1;
    }
    /* release what the press did, even if the mapping changed meanwhile */
    if (bm_held[b] <= 0) {
        return 0;
    }
    v = &bm_values[bm_held[b]];
    if (v->type == BM_JOY) {
        joystick_set_value_and(bm_held_port[b], (BYTE)~v->a);
    } else if (v->type == BM_KEY) {
        keyboard_set_keyarr(v->a, v->b, 0);
    }
    bm_held[b] = -1;
    return 1;
}

static char *bm_map_file(void)
{
    char *state = qm_state_file();          /* .../saves/<game>.vsf */
    char *dot = strrchr(state, '.');
    char *name;

    *dot = '\0';
    name = util_concat(state, ".map", NULL);
    lib_free(state);
    return name;
}

static void bm_load(void)
{
    char *name = bm_map_file();
    FILE *f = fopen(name, "r");
    char line[128];
    int b, i;

    for (b = 0; b < BM_NUM_BUTTONS; b++) {
        bm_map[b] = 0;
    }
    lib_free(name);
    if (f == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (eq == NULL) {
            continue;
        }
        *eq++ = '\0';
        eq[strcspn(eq, "\r\n")] = '\0';
        for (b = 0; b < BM_NUM_BUTTONS; b++) {
            if (!strcmp(line, bm_button_names[b])) {
                for (i = 0; i < BM_NUM_VALUES; i++) {
                    if (!strcmp(eq, bm_values[i].name)) {
                        bm_map[b] = i;
                    }
                }
            }
        }
    }
    fclose(f);
}

static void bm_save(void)
{
    char *name = bm_map_file();
    FILE *f;
    int b, custom = 0;

    for (b = 0; b < BM_NUM_BUTTONS; b++) {
        custom |= bm_map[b] != 0;
    }
    if (!custom) {
        remove(name);                   /* all default: no file needed */
    } else if ((f = fopen(name, "w")) != NULL) {
        for (b = 0; b < BM_NUM_BUTTONS; b++) {
            fprintf(f, "%s=%s\n", bm_button_names[b], bm_values[bm_map[b]].name);
        }
        fflush(f);
        fsync(fileno(f));
        fclose(f);
    }
    lib_free(name);
}

/* One submenu per button listing all the values; data = button << 8 | value */
static ui_menu_entry_t *bm_value_menus[BM_NUM_BUTTONS];

static UI_MENU_CALLBACK(bm_value_callback)
{
    int b = vice_ptr_to_int(param) >> 8, v = vice_ptr_to_int(param) & 0xff;

    if (activated) {
        bm_map[b] = v;
        bm_save();
    }
    return bm_map[b] == v ? sdl_menu_text_tick : NULL;
}

static UI_MENU_CALLBACK(bm_button_callback)
{
    static char text[32];
    int b;

    for (b = 0; b < BM_NUM_BUTTONS; b++) {
        if (param == (ui_callback_data_t)bm_value_menus[b]) {
            break;
        }
    }
    if (b == BM_NUM_BUTTONS) {
        return "->";
    }
    snprintf(text, sizeof(text), "-> %s", bm_values[bm_map[b]].name);
    return text;
}

static UI_MENU_CALLBACK(bm_reset_callback)
{
    int b;

    if (activated) {
        for (b = 0; b < BM_NUM_BUTTONS; b++) {
            bm_map[b] = 0;
        }
        bm_save();
    }
    return NULL;
}

static ui_menu_entry_t bm_menu[BM_NUM_BUTTONS + 3];

static void bm_menu_create(void)
{
    static const char *labels[BM_NUM_BUTTONS] = {
        /* same width, so the values line up */
        "D-pad up   ", "D-pad down ", "D-pad left ", "D-pad right",
        "Button A   ", "Button B   ", "Button X   ", "Button Y   ", "Button L   ", "Button R   "
    };
    int b, v;

    for (b = 0; b < BM_NUM_BUTTONS; b++) {
        ui_menu_entry_t *m = lib_calloc(BM_NUM_VALUES + 1, sizeof(ui_menu_entry_t));
        for (v = 0; v < BM_NUM_VALUES; v++) {
            m[v].string = (char *)bm_values[v].name;
            m[v].type = MENU_ENTRY_RESOURCE_RADIO;
            m[v].callback = bm_value_callback;
            m[v].data = int_to_void_ptr((b << 8) | v);
        }
        m[BM_NUM_VALUES].string = NULL;
        m[BM_NUM_VALUES].type = MENU_ENTRY_TEXT;
        bm_value_menus[b] = m;

        bm_menu[b].string = (char *)labels[b];
        bm_menu[b].type = MENU_ENTRY_SUBMENU;
        bm_menu[b].callback = bm_button_callback;
        bm_menu[b].data = (ui_callback_data_t)m;
        bm_held[b] = -1;
    }
    bm_menu[b].string = "";
    bm_menu[b].type = MENU_ENTRY_TEXT;
    bm_menu[b].callback = seperator_callback;
    bm_menu[b].data = NULL;
    b++;
    bm_menu[b].string = "Reset to default";
    bm_menu[b].type = MENU_ENTRY_OTHER;
    bm_menu[b].callback = bm_reset_callback;
    bm_menu[b].data = NULL;
    b++;
    bm_menu[b].string = NULL;
    bm_menu[b].type = MENU_ENTRY_TEXT;
}

static UI_MENU_CALLBACK(qm_load_game_callback)
{
    char *name;

    if (activated) {
        name = sdl_ui_file_selection_dialog("Load game (autostart)", FILEREQ_MODE_CHOOSE_FILE);
        if (name != NULL) {
            if (autostart_autodetect(name, NULL, 0, AUTOSTART_MODE_RUN) < 0) {
                ui_error("Could not start this file.");
                lib_free(name);
                return NULL;
            }
            qm_set_game(name);
            qm_find_disks(name);
            lib_free(name);
            return sdl_menu_text_exit_ui;
        }
    }
    return NULL;
}

static UI_MENU_CALLBACK(qm_insert_disk_callback)
{
    char *name;

    if (activated) {
        name = sdl_ui_file_selection_dialog("Insert disk or tape", FILEREQ_MODE_CHOOSE_FILE);
        if (name != NULL) {
            const char *ext = strrchr(name, '.');
            if (ext != NULL && (!strcasecmp(ext, ".t64") || !strcasecmp(ext, ".tap"))) {
                /* tape: put it in the datasette; PLAY is pressed automatically
                   when the game asks for it */
                if (!strcasecmp(ext, ".t64")) {
                    /* .t64 files hold programs, not tape signals: they can
                       only be loaded through VICE's kernal traps */
                    resources_set_int("VirtualDevices", 1);
                }
                if (tape_image_attach(1, name) < 0) {
                    ui_error("Cannot attach this tape image.");
                } else if (qm_game == NULL) {
                    qm_set_game(name);
                }
                lib_free(name);
                return sdl_menu_text_exit_ui;
            }
            if (file_system_attach_disk(8, name) < 0) {
                ui_error("Cannot attach this disk image.");
            } else {
                if (qm_game == NULL) {
                    qm_set_game(name);
                }
                qm_find_disks(name);
            }
            lib_free(name);
            return sdl_menu_text_exit_ui;
        }
    }
    return NULL;
}

static UI_MENU_CALLBACK(qm_next_disk_callback)
{
    static char text[16];

    if (activated) {
        if (qm_disk_count < 2) {
            ui_message("No other disk found for this game.\nUse \"Insert disk\".");
            return NULL;
        }
        qm_disk_cur = (qm_disk_cur + 1) % qm_disk_count;
        if (file_system_attach_disk(8, qm_disks[qm_disk_cur]) < 0) {
            ui_error("Cannot attach the next disk.");
            return NULL;
        }
        return sdl_menu_text_exit_ui;
    }
    if (qm_disk_count < 2) {
        return NULL;
    }
    sprintf(text, "%d/%d", qm_disk_cur + 1, qm_disk_count);
    return text;
}

static UI_MENU_CALLBACK(qm_save_state_callback)
{
    char *name;

    if (activated) {
        char *tmp;

        name = qm_state_file();
        tmp = util_concat(name, ".new", NULL);
        /* No disk or ROM images inside the state: they stay attached, and
           the state stays small and quick to write to the SD card. Write a
           new file first so a failed save never destroys the previous one. */
        if (machine_write_snapshot(tmp, 0, 0, 0) < 0) {
            log_error(LOG_DEFAULT, "Quick menu: cannot write state %s", tmp);
            remove(tmp);
            snapshot_display_error();
        } else {
            sync();
            remove(name);
            if (rename(tmp, name) != 0) {
                ui_error("Cannot save the state.");
            } else {
                sync();
                ui_message("State saved.");
            }
        }
        lib_free(tmp);
        lib_free(name);
    }
    return NULL;
}

static UI_MENU_CALLBACK(qm_load_state_callback)
{
    char *name;

    if (activated) {
        name = qm_state_file();
        if (!util_file_exists(name)) {
            ui_message("No saved state for this game yet.");
            lib_free(name);
            return NULL;
        }
        if (machine_read_snapshot(name, 0) < 0) {
            /* VICE resets the C64 after a failed load; show the reason */
            log_error(LOG_DEFAULT, "Quick menu: cannot load state %s", name);
            snapshot_display_error();
            lib_free(name);
            return sdl_menu_text_exit_ui;
        }
        lib_free(name);
        return sdl_menu_text_exit_ui;
    }
    return NULL;
}

static UI_MENU_CALLBACK(qm_joyport_callback)
{
    int port2 = 0;

    if (activated) {
        sdljoy_swap_ports();
    }
    resources_get_int("JoyDevice2", &port2);
    return port2 ? "port 2" : "port 1";
}

static UI_MENU_CALLBACK(qm_warp_callback)
{
    return sdl_ui_menu_toggle_helper(activated, "WarpMode");
}

static UI_MENU_CALLBACK(qm_reset_callback)
{
    if (activated) {
        machine_trigger_reset(MACHINE_RESET_MODE_SOFT);
        return sdl_menu_text_exit_ui;
    }
    return NULL;
}

static UI_MENU_CALLBACK(qm_save_settings_callback)
{
    if (activated) {
        if (resources_save(NULL) < 0) {
            ui_error("Cannot save the settings.");
        } else {
            ui_message("Settings saved.");
        }
    }
    return NULL;
}

static const ui_menu_entry_t x64_quick_menu[] = {
    { "Load game",
      MENU_ENTRY_DIALOG,
      qm_load_game_callback,
      NULL },
    { "Insert disk/tape",
      MENU_ENTRY_DIALOG,
      qm_insert_disk_callback,
      NULL },
    { "Next disk",
      MENU_ENTRY_OTHER,
      qm_next_disk_callback,
      NULL },
    SDL_MENU_ITEM_SEPARATOR,
    { "Save state",
      MENU_ENTRY_OTHER,
      qm_save_state_callback,
      NULL },
    { "Load state",
      MENU_ENTRY_OTHER,
      qm_load_state_callback,
      NULL },
    { "Button mapping",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)bm_menu },
    SDL_MENU_ITEM_SEPARATOR,
    { "Joystick",
      MENU_ENTRY_OTHER,
      qm_joyport_callback,
      NULL },
    { "Virtual keyboard",
      MENU_ENTRY_OTHER,
      vkbd_callback,
      NULL },
    { "Warp speed",
      MENU_ENTRY_RESOURCE_TOGGLE,
      qm_warp_callback,
      NULL },
    { "Reset",
      MENU_ENTRY_OTHER,
      qm_reset_callback,
      NULL },
    SDL_MENU_ITEM_SEPARATOR,
    { "Save settings",
      MENU_ENTRY_OTHER,
      qm_save_settings_callback,
      NULL },
    { "All settings",
      MENU_ENTRY_SUBMENU,
      submenu_callback,
      (ui_callback_data_t)x64_main_menu },
    { "Quit",
      MENU_ENTRY_OTHER,
      quit_callback,
      NULL },
    SDL_MENU_LIST_END
};

/* C64-style colours: light blue text on blue */
static void x64ui_set_menu_params(int index, menu_draw_t *menu_draw)
{
    menu_draw->color_front = 14;
    menu_draw->color_back = 6;
}
#endif /* RETROFW */

int c64ui_init(void)
{
#ifdef SDL_DEBUG
    fprintf(stderr, "%s\n", __func__);
#endif

#ifdef RETROFW
    sdl_ui_set_menu_params = x64ui_set_menu_params;
    bm_menu_create();
    {
        /* VICE puts its temporary files in <emulator>/tmp */
        char *tmpdir = util_concat(archdep_boot_path(), "/tmp", NULL);
        mkdir(tmpdir, 0755);
        lib_free(tmpdir);
    }
#else
    sdl_ui_set_menu_params = NULL;
#endif

    uijoyport_menu_create(1, 1, 1, 1, 0);
    uisampler_menu_create();
    uicart_menu_create();
    uidrive_menu_create();
    uikeyboard_menu_create();
    uipalette_menu_create("VICII", NULL);
    uisid_menu_create();
    uiclockport_rr_mmc_menu_create();
    uiclockport_ide64_menu_create();

#ifdef RETROFW
    sdl_ui_set_main_menu(x64_quick_menu);
#else
    sdl_ui_set_main_menu(x64_main_menu);
#endif
    sdl_ui_set_menu_font(mem_chargen_rom + 0x800, 8, 8);
    sdl_vkbd_set_vkbd(&vkbd_c64);

#ifdef HAVE_FFMPEG
    sdl_menu_ffmpeg_init();
#endif

    return 0;
}

void c64ui_shutdown(void)
{
    uikeyboard_menu_shutdown();
    uisid_menu_shutdown();
    uicart_menu_shutdown();
    uipalette_menu_shutdown();

#ifdef HAVE_MIDI
    sdl_menu_midi_in_free();
    sdl_menu_midi_out_free();
#endif

#ifdef HAVE_PCAP
    sdl_menu_ethernet_interface_free();
#endif

#ifdef HAVE_FFMPEG
    sdl_menu_ffmpeg_shutdown();
#endif
}
