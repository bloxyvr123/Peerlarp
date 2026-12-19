/* Recovered Xbox platform adapter for BearSSL 0.6.
 * The console kernel supplies the entropy; BearSSL receives 32 seed bytes.
 * This implementation is reconstructed C, not an upstream BearSSL file.
 */
#include "inner.h"

extern void XeCryptRandom(void *buffer, unsigned long length);

static int seeder_xbox(const br_prng_class **ctx)
{
    unsigned char seed[32];
    XeCryptRandom(seed, sizeof seed);
    (*ctx)->update(ctx, seed, sizeof seed);
    return 1;
}

br_prng_seeder br_prng_seeder_system(const char **name)
{
    if (name != NULL) {
        *name = "xbox";
    }
    return &seeder_xbox;
}
