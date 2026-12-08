/* Run with the path to a fresh temporary copy of mods/preloaded. */
#include "recomp_launcher.h"
#include "mod_runtime.h"
#include "snesrecomp_rom_identity.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/snes.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Failed at line %d: %s (%s)\n", __LINE__, #expr, \
            snes_mod_runtime_last_error_c()); return 1; } } while (0)

int main(int argc, char **argv) {
    static uint8_t image[0x100000];
    static Cart cart;
    static Snes machine;
    cart.type = CART_LOROM;
    cart.rom = image;
    cart.romSize = cart.romImageSize = sizeof(image);
    machine.cart = &cart;
    g_snes = &machine;
    CHECK(argc == 2);
    CHECK(snes_mod_runtime_initialize_c(argv[1], SNESRECOMP_ROM_GAME_ID,
                                        SNESRECOMP_ROM_EXPECTED_SHA256));
    const RecompLauncherCModProvider *p = snes_mod_runtime_launcher_provider_c();
    CHECK(p);
    const char *pkg = "tmnt.cheats";
    int count = 0;
    for (int i = 0; i < p->feature_count(p->ctx); ++i) {
        RecompLauncherCModFeature f = {0};
        CHECK(p->feature_get(p->ctx, i, &f));
        if (strcmp(f.package_id, pkg)) continue;
        CHECK(!f.enabled && !f.has_error);
        ++count;
    }
    CHECK(count == 55);
    /* Validate every entry and all compiled plugin registrations. */
    for (int i = 0; i < count; ++i) {
        char id[20];
        snprintf(id, sizeof(id), "cheat%d", i);
        CHECK(p->feature_enable(p->ctx, pkg, id, 1));
        CHECK(snes_mod_runtime_commit_c(NULL));
        CHECK(p->feature_enable(p->ctx, pkg, id, 0));
    }
    CHECK(p->feature_enable(p->ctx, pkg, "cheat0", 1));
    CHECK(p->feature_enable(p->ctx, pkg, "cheat37", 1));
    CHECK(!snes_mod_runtime_feature_enabled_c(pkg, "cheat0"));
    CHECK(p->feature_enable(p->ctx, pkg, "cheat31", 1));
    CHECK(p->feature_enable(p->ctx, pkg, "cheat3", 1));
    CHECK(snes_mod_runtime_commit_c(NULL));
    memset(image, 0xff, sizeof(image));
    memset(g_ram, 0xff, sizeof(g_ram));
    snes_mod_runtime_activate_plugins_c();
    CHECK(image[0x2629] == 0xd8 && image[0x2628] == 0xff);
    snes_mod_runtime_frame_tick_c();
    CHECK(g_ram[0x44a] == 0x50 && g_ram[0x44b] == 0xff);
    for (int i = 0; i < 7; ++i) CHECK(g_ram[0x91a + i * 0x70] == 0);
    CHECK(p->feature_enable(p->ctx, pkg, "cheat37", 0));
    CHECK(snes_mod_runtime_commit_c(NULL));
    snes_mod_runtime_activate_plugins_c();
    g_ram[0x44a] = 0;
    snes_mod_runtime_frame_tick_c();
    CHECK(g_ram[0x44a] == 0);
    puts("55 cheats validated; ROM, WRAM, conflicts and deactivation passed.");
    return 0;
}
