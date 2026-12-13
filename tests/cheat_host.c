/* Test-only host for cheat_probe. Keep the real mod resolver and plugins. */
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "content_variant.h"
#include "snes/interp_bridge.h"
#include "snes/tier2_capture.h"

uint8 g_ram[0x20000];
Snes *g_snes;
void interp_bridge_set_scheduler_aot_policy(int enabled) { (void)enabled; }
void tier2_capture_set_selection(int enabled) { (void)enabled; }
int tier2_capture_exposed(void) { return 0; }
int tier2_capture_enabled(void) { return 0; }
const char *tier2_capture_setting_source(void) { return "test"; }
void snes_variant_clear_declared(void) {}
const SnesContentVariant *snes_variant_register_declared(const SnesVariantDecl *decl) {
    (void)decl;
    return NULL;
}
