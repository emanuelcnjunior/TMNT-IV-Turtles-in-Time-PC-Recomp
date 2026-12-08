/* The mod resolver admits these plugins against the verified USA image.
 * Each launch activates the selected plugins on a freshly loaded cartridge. */
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "mod_runtime.h"
#include "snes/snes.h"
#include "snes/interp_bridge.h"

static bool verified_cart(void) {
    return g_snes && g_snes->cart && g_snes->cart->rom &&
           g_snes->cart->type == CART_LOROM && g_snes->cart->romImageSize == 0x100000;
}

static void reset_cheats(void) {
    /* Let stock games use the normal compiled dispatch policy again. */
    interp_bridge_set_scheduler_aot_policy(-1);
}

/* Shared plugin IDs let the launcher deselect overlapping cheat entries. */
static void claim_address(void) {}

#include "cheat_catalog.inc"
