#include "TerrainLayers.h"

void TerrainLayerWeightsFromTexel(uint8 red, uint8 green, uint8 blue, uint8 alpha, bool bHasAlpha,
                                  TerrainLayerWeights &weights)
{
    weights.red = (float)red * (1.0f / 255.0f);
    weights.green = (float)green * (1.0f / 255.0f);
    weights.blue = (float)blue * (1.0f / 255.0f);
    // a .btx without an alpha channel keeps 255 in the fourth byte: filler, not all of the base layer
    weights.alpha = bHasAlpha ? (float)alpha * (1.0f / 255.0f) : 0.0f;
}

// one layer laid over the colour built so far: mix(from, to, weight), as the shader's own mix is
static void BlendTowards(const float from[3], const float to[3], float weight, float out[3])
{
    for (int32 i = 0; i < 3; i++)
        out[i] = from[i] * (1.0f - weight) + to[i] * weight;
}

void TerrainLayerBlend(const float layers[4][3], const TerrainLayerWeights &weights, TerrainLayerBlendMode mode,
                       float out[3])
{
    const float *cA = layers[3]; // the base: what a black mask shows
    const float *cB = layers[2];
    const float *cG = layers[1];
    const float *cR = layers[0];
    int32 i;

    switch (mode)
    {
    case TERRAIN_LAYER_BLEND_AVERAGE:
    {
        const float sum = weights.alpha + weights.blue + weights.green + weights.red;

        for (i = 0; i < 3; i++)
            out[i] = cA[i] * weights.alpha + cB[i] * weights.blue + cG[i] * weights.green + cR[i] * weights.red;

        // nothing weighed anything: the base, not a division by nothing and its noise
        if (sum > 0.02f)
            for (i = 0; i < 3; i++)
                out[i] /= sum;
        else
            for (i = 0; i < 3; i++)
                out[i] = cA[i];
        break;
    }
    case TERRAIN_LAYER_BLEND_STACK:
        for (i = 0; i < 3; i++)
            out[i] = cR[i];
        BlendTowards(out, cG, weights.green, out);
        BlendTowards(out, cB, weights.blue, out);
        BlendTowards(out, cA, weights.alpha, out);
        break;
    case TERRAIN_LAYER_BLEND_INVERTED:
    {
        const float iA = 1.0f - weights.alpha, iB = 1.0f - weights.blue, iG = 1.0f - weights.green,
                    iR = 1.0f - weights.red;
        float sum = iA + iB + iG + iR;

        // a mask of 255 everywhere inverts to nothing at all: the shader's own floor keeps it finite
        if (sum < 0.02f)
            sum = 0.02f;

        for (i = 0; i < 3; i++)
            out[i] = (cA[i] * iA + cB[i] * iB + cG[i] * iG + cR[i] * iR) / sum;
        break;
    }
    case TERRAIN_LAYER_BLEND_BASE:
    default:
        // the base, then blue, green and red over it: the weights are the layers' own shares, so black leaves the base
        for (i = 0; i < 3; i++)
            out[i] = cA[i];
        BlendTowards(out, cB, weights.blue, out);
        BlendTowards(out, cG, weights.green, out);
        BlendTowards(out, cR, weights.red, out);
        break;
    }
}

// What the renderer runs for a landscape material, written from the formulas above. GLSL ES 1.00 without its prelude:
// RQES2ShaderBuilder emits the version, the precision, the varyings the geometry has (Out_Tex0 the cell's UV, Out_Color
// the baked light) and Diffuse's sampler, which is the base layer's here, as it is every material's first.
static const char TerrainLayerSource[] = "uniform sampler2D TerrainLayerB;\n"
                                         "uniform sampler2D TerrainLayerG;\n"
                                         "uniform sampler2D TerrainLayerR;\n"
                                         "uniform sampler2D TerrainMask;\n"
                                         "uniform lowp float TerrainBlendMode;\n"
                                         "uniform lowp float TerrainMaskAlpha;\n"
                                         "uniform mediump float TerrainTile;\n"
                                         "void main()\n"
                                         "{\n"
                                         "    mediump vec2 layerUv = Out_Tex0 * TerrainTile;\n"
                                         "    lowp vec3 cA = texture2D(Diffuse, layerUv).rgb;\n"
                                         "    lowp vec3 cB = texture2D(TerrainLayerB, layerUv).rgb;\n"
                                         "    lowp vec3 cG = texture2D(TerrainLayerG, layerUv).rgb;\n"
                                         "    lowp vec3 cR = texture2D(TerrainLayerR, layerUv).rgb;\n"
                                         "    lowp vec4 mask = texture2D(TerrainMask, Out_Tex0);\n"
                                         "    lowp float wR = mask.r;\n"
                                         "    lowp float wG = mask.g;\n"
                                         "    lowp float wB = mask.b;\n"
                                         "    lowp float wA = mask.a * TerrainMaskAlpha;\n"
                                         "    lowp vec3 res;\n"
                                         "    if (TerrainBlendMode == 1.0) {\n"
                                         "        res = cR;\n"
                                         "        res = mix(res, cG, wG);\n"
                                         "        res = mix(res, cB, wB);\n"
                                         "        res = mix(res, cA, wA);\n"
                                         "    } else if (TerrainBlendMode == 2.0) {\n"
                                         "        res = cA;\n"
                                         "        res = mix(res, cB, wB);\n"
                                         "        res = mix(res, cG, wG);\n"
                                         "        res = mix(res, cR, wR);\n"
                                         "    } else if (TerrainBlendMode == 3.0) {\n"
                                         "        lowp float iA = 1.0 - wA;\n"
                                         "        lowp float iB = 1.0 - wB;\n"
                                         "        lowp float iG = 1.0 - wG;\n"
                                         "        lowp float iR = 1.0 - wR;\n"
                                         "        lowp float sum = iA + iB + iG + iR;\n"
                                         "        res = (cA * iA + cB * iB + cG * iG + cR * iR) / max(sum, 0.02);\n"
                                         "    } else {\n"
                                         "        lowp float sum = wA + wB + wG + wR;\n"
                                         "        res = cA * wA + cB * wB + cG * wG + cR * wR;\n"
                                         "        res = (sum > 0.02) ? res / sum : cA;\n"
                                         "    }\n"
                                         "    res = res * Out_Color.rgb;\n"
                                         // the port's own: the builder defines this when the draw has fog
                                         "#ifdef TERRAIN_LAYERS_FOG\n"
                                         "    res = mix(res, FogColor, clamp(Out_FogAmt, 0.0, 1.0));\n"
                                         "#endif\n"
                                         "    gl_FragColor = vec4(res, 1.0);\n"
                                         "}\n";

const char *TerrainLayerFragmentSource()
{
    return TerrainLayerSource;
}
