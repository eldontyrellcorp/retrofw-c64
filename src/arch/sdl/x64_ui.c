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
        name = sdl_ui_file_selection_dialog("Insert disk in drive 8", FILEREQ_MODE_CHOOSE_FILE);
        if (name != NULL) {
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
    { "Insert disk",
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
