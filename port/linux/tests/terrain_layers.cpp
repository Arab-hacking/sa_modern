// A landscape material's four layers (src/Game/Pipes/TerrainLayers.cpp; MatFX effect 9, read in
// plugin/matfx/rpmatfx.c): the weights a mask texel gives, the four ways of mixing by them, and the shader's text
// naming the same uniforms and formulas. The numbers are the viewer's own (its MODEL_FS and applyLandUniforms), from
// the data: a black mask leaves the base layer, a red channel alone gives the red slot's layer. Run by ctest.
#include "Pipes/TerrainLayers.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static unsigned long checks;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(condition)) {                                                                                            \
            if (failures < 20)                                                                                         \
                fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                         \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static bool Close(float a, float b)
{
    return fabsf(a - b) < 1e-5f;
}

static bool Close3(const float a[3], const float b[3])
{
    return Close(a[0], b[0]) && Close(a[1], b[1]) && Close(a[2], b[2]);
}

// four layers, one per mask channel, as different as they can be, and the base a mid grey so half mixes are plain
static const float Layers[4][3] = {
    {1.0f, 0.0f, 0.0f},  // red: the red channel's layer
    {0.0f, 1.0f, 0.0f},  // green
    {0.0f, 0.0f, 1.0f},  // blue
    {0.5f, 0.5f, 0.5f},  // alpha: the base
};

static void CheckWeights()
{
    TerrainLayerWeights w;

    TerrainLayerWeightsFromTexel(255, 0, 0, 255, true, w);
    CHECK(Close(w.red, 1.0f) && Close(w.green, 0.0f) && Close(w.blue, 0.0f) && Close(w.alpha, 1.0f));

    // a black mask: nothing is asked for, the base shows
    TerrainLayerWeightsFromTexel(0, 0, 0, 0, true, w);
    CHECK(Close(w.red, 0.0f) && Close(w.green, 0.0f) && Close(w.blue, 0.0f) && Close(w.alpha, 0.0f));

    TerrainLayerWeightsFromTexel(128, 64, 32, 16, true, w);
    CHECK(Close(w.red, 128.0f / 255.0f) && Close(w.green, 64.0f / 255.0f) && Close(w.blue, 32.0f / 255.0f) &&
          Close(w.alpha, 16.0f / 255.0f));

    // a .btx without an alpha channel keeps 255 there, which is filler: it must not weigh the base in
    TerrainLayerWeightsFromTexel(0, 0, 0, 255, false, w);
    CHECK(Close(w.alpha, 0.0f));

    TerrainLayerWeightsFromTexel(255, 255, 255, 255, true, w);
    CHECK(Close(w.red, 1.0f) && Close(w.green, 1.0f) && Close(w.blue, 1.0f) && Close(w.alpha, 1.0f));
}

static void CheckBase()
{
    TerrainLayerWeights w;
    float out[3];

    // the mask asks for the red layer alone: it is what shows (traffic on sand must come out as the red slot's layer)
    TerrainLayerWeightsFromTexel(255, 0, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_BASE, out);
    CHECK(Close3(out, Layers[0]));

    // a black mask asks for nothing: the base layer, untouched
    TerrainLayerWeightsFromTexel(0, 0, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_BASE, out);
    CHECK(Close3(out, Layers[3]));

    // the same when there is no alpha channel and the texel's fourth byte says 255
    TerrainLayerWeightsFromTexel(0, 0, 0, 255, false, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_BASE, out);
    CHECK(Close3(out, Layers[3]));

    // green alone, half strength: halfway between the base and the green layer
    TerrainLayerWeightsFromTexel(0, 128, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_BASE, out);
    {
        const float weight = 128.0f / 255.0f;
        const float half[3] = {Layers[3][0] * (1.0f - weight) + Layers[1][0] * weight,
                               Layers[3][1] * (1.0f - weight) + Layers[1][1] * weight,
                               Layers[3][2] * (1.0f - weight) + Layers[1][2] * weight};
        CHECK(Close3(out, half));
    }

    // all four full: red is laid last, so it covers the rest
    TerrainLayerWeightsFromTexel(255, 255, 255, 255, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_BASE, out);
    CHECK(Close3(out, Layers[0]));
}

static void CheckOtherModes()
{
    TerrainLayerWeights w;
    float out[3];

    // STACK: red at the bottom, the base on top
    TerrainLayerWeightsFromTexel(0, 0, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_STACK, out);
    CHECK(Close3(out, Layers[0]));

    TerrainLayerWeightsFromTexel(0, 255, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_STACK, out);
    CHECK(Close3(out, Layers[1]));

    TerrainLayerWeightsFromTexel(0, 0, 0, 255, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_STACK, out);
    CHECK(Close3(out, Layers[3]));

    // AVERAGE: equal shares are the plain mean of the four; a black mask is the base, not a division by nothing
    TerrainLayerWeightsFromTexel(255, 255, 255, 255, true, w);
    for (int i = 0; i < 3; i++)
        out[i] = 0.0f;
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_AVERAGE, out);
    {
        const float mean[3] = {(Layers[0][0] + Layers[1][0] + Layers[2][0] + Layers[3][0]) * 0.25f,
                               (Layers[0][1] + Layers[1][1] + Layers[2][1] + Layers[3][1]) * 0.25f,
                               (Layers[0][2] + Layers[1][2] + Layers[2][2] + Layers[3][2]) * 0.25f};
        CHECK(Close3(out, mean));
    }

    TerrainLayerWeightsFromTexel(0, 0, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_AVERAGE, out);
    CHECK(Close3(out, Layers[3]));

    // INVERTED: 0 means the layer shows, so a black mask is the mean of the four and a white one is nothing
    TerrainLayerWeightsFromTexel(0, 0, 0, 0, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_INVERTED, out);
    {
        const float mean[3] = {(Layers[0][0] + Layers[1][0] + Layers[2][0] + Layers[3][0]) * 0.25f,
                               (Layers[0][1] + Layers[1][1] + Layers[2][1] + Layers[3][1]) * 0.25f,
                               (Layers[0][2] + Layers[1][2] + Layers[2][2] + Layers[3][2]) * 0.25f};
        CHECK(Close3(out, mean));
    }

    TerrainLayerWeightsFromTexel(255, 255, 255, 255, true, w);
    TerrainLayerBlend(Layers, w, TERRAIN_LAYER_BLEND_INVERTED, out);
    CHECK(Close(out[0], 0.0f) && Close(out[1], 0.0f) && Close(out[2], 0.0f));
    CHECK(out[0] == out[0] && out[1] == out[1] && out[2] == out[2]);  // finite, not a NaN out of 0 / 0
}

// Every mode is a weighted mean of the four layers' own colours, so no mask texel can leave the box they span: a value
// outside it would be a blend that invents colour (the viewer's "bursts" out of a nearly black mask were its mode 0)
static void CheckInsideLayers()
{
    uint32 seed = 12345;

    for (int mode = 0; mode <= 3; mode++)
        for (int texel = 0; texel < 512; texel++)
        {
            uint8 channels[4];
            TerrainLayerWeights w;
            float out[3];

            for (int i = 0; i < 4; i++)
            {
                seed = seed * 1664525u + 1013904223u;
                channels[i] = (uint8)(seed >> 24);
            }

            TerrainLayerWeightsFromTexel(channels[0], channels[1], channels[2], channels[3], true, w);
            TerrainLayerBlend(Layers, w, (TerrainLayerBlendMode)mode, out);

            for (int i = 0; i < 3; i++)
            {
                float lowest = Layers[0][i], highest = Layers[0][i];

                for (int layer = 1; layer < 4; layer++)
                {
                    if (Layers[layer][i] < lowest)
                        lowest = Layers[layer][i];
                    if (Layers[layer][i] > highest)
                        highest = Layers[layer][i];
                }

                CHECK(out[i] >= lowest - 1e-5f && out[i] <= highest + 1e-5f);
            }
        }
}

// The shader is the renderer's copy of the same arithmetic: it must name the uniforms the renderer binds and weigh the
// mask's alpha the same way (only when the .btx has one)
static void CheckShader()
{
    const char *source = TerrainLayerFragmentSource();
    static const char *const names[] = {"TerrainLayerB",  "TerrainLayerG",   "TerrainLayerR",  "TerrainMask",
                                        "TerrainBlendMode", "TerrainMaskAlpha", "TerrainTile",  "Out_Tex0",
                                        "Out_Color"};
    static const char *const formulas[] = {"mix(res, cR, wR)", "mix(res, cG, wG)", "mix(res, cB, wB)",
                                           "mask.a * TerrainMaskAlpha", "max(sum, 0.02)", "gl_FragColor"};

    CHECK(source != NULL && source[0] != '\0');
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        CHECK(strstr(source, names[i]) != NULL);
    for (size_t i = 0; i < sizeof(formulas) / sizeof(formulas[0]); i++)
        CHECK(strstr(source, formulas[i]) != NULL);

    // the layers repeat over a cell and the mask doesn't: the mask is sampled at the cell's own UV
    CHECK(strstr(source, "texture2D(TerrainMask, Out_Tex0)") != NULL);
    CHECK(strstr(source, "Out_Tex0 * TerrainTile") != NULL);

    CHECK(TERRAIN_LAYER_BLEND_DEFAULT == TERRAIN_LAYER_BLEND_BASE);
}

int main()
{
    CheckWeights();
    CheckBase();
    CheckOtherModes();
    CheckInsideLayers();
    CheckShader();

    if (failures != 0)
    {
        fprintf(stderr, "%d of %lu checks failed\n", failures, checks);
        return 1;
    }

    printf("terrain layers: %lu checks\n", checks);
    return 0;
}
