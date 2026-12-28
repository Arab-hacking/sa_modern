#include <string.h>
#include "stubbedgl.h"
#include "emuinternal.h"
#include "emushader.h"
#include "../rq/RQMatrix.h"
#include "../rq/RQShader.h"
#include "../rq/RQBackend.h"
#include "../rq/RQTexture.h"
#include "../rq/RQVector.h"

EmuShader *EmuShader::curCustomShader = NULL;

GLvoid *emu_CustomShaderCreate(const char *pixelCode, const char *vertexCode)
{
    EmuShader *newShader = new EmuShader(pixelCode, vertexCode);
    return newShader;
}

void emu_CustomShaderDelete(GLvoid *toDelete)
{
    delete (EmuShader *)toDelete;
}

void emu_CustomShaderSet(GLvoid *withShader)
{
    EmuShader::SetCustomShader((EmuShader *)withShader);
    curAssignedShader = NULL;
    if (withShader)
        EmuShader::curSelectedShader = ((EmuShader *)withShader)->GetShader();
}

GLvoid *emu_GetCustomShader()
{
    return EmuShader::curCustomShader;
}

void emu_CustomShaderUniform(GLvoid *withShader, unsigned int id, int numFloats, GLfloat *floatData)
{
    RQShader *shader = ((EmuShader *)withShader)->GetShader();
    shader->SetVectorConstant((RQShaderVectorConstantID)id, floatData, numFloats);
}

RQVector waterVars(0.0f, 0.0f, 0.0f, 1.0f);

// PC: Android's water detail shader isn't PC's (item 8): PC's CWaterLevel never calls this, and nothing is set
void emu_SetWater(GLboolean enabled)
{
}

// The water shader's constants: the animation time, and two fixed factors (1/90 and 0.65)
void emu_SetWaterTime(float val)
{
    static float waterAlphaDist = 1.0f / 90.0f;
    static float waterSpecMult = 0.65f;

    waterVars.x = val;
    waterVars.y = waterAlphaDist;
    waterVars.z = waterSpecMult;
}

float colorInterp;

void emu_SetSecondVertexColor(GLboolean enabled, GLfloat interpAmt)
{
    if (enabled)
    {
        curShaderStateFlags |= SHADERFLAG_COLOR2;
        colorInterp = interpAmt;
    }
    else
        curShaderStateFlags &= ~SHADERFLAG_COLOR2;
}

// values is a column-major 4x4 GL matrix. Only its 2D affine part goes into the current texture matrix: the x and y
// rows of the first two columns and of the translation (values[12], values[13]); the rest stays the identity
void emu_SetTextureMatrixEnabled(float *values, GLboolean with)
{
    if (with)
    {
        curShaderStateFlags |= SHADERFLAG_TEXMATRIX;

        RQMatrix *mat = GetCurrentTextureMatrix();
        *mat = RQMatrix::Identity;
        mat->f11 = values[0];
        mat->f21 = values[1];
        mat->f12 = values[4];
        mat->f22 = values[5];
        mat->f13 = values[12];
        mat->f23 = values[13];
    }
    else
        curShaderStateFlags &= ~SHADERFLAG_TEXMATRIX;
}

// PC: the landscape materials' programs, one per set of flags a draw of theirs was given (the light count differs
// between cells), built on first use and kept for the session as the closet's own are
struct EmuTerrainProgram
{
    unsigned int flags;
    EmuShader *shader;
    EmuTerrainProgram *next;
};

static EmuTerrainProgram *terrainPrograms = NULL;

static EmuShader *GetTerrainProgram(unsigned int flags)
{
    EmuTerrainProgram *program;

    for (program = terrainPrograms; program != NULL; program = program->next)
    {
        if (program->flags == flags)
            return program->shader;
    }

    const char *pixelSource = NULL;
    const char *vertexSource = NULL;

    RQShader::BuildTerrainSource(flags, &pixelSource, &vertexSource);

    program = new EmuTerrainProgram;
    program->flags = flags;
    program->shader = new EmuShader(pixelSource, vertexSource);
    program->next = terrainPrograms;
    terrainPrograms = program;

    return program->shader;
}

void emu_SetTerrainLayers(void *textureB, void *textureG, void *textureR, void *textureMask, float tile, float maskAlpha,
                          int blendMode, bool hasNormals)
{
    void *textures[4];
    unsigned int flags;
    EmuShader *shader;
    float mode = (float)blendMode;
    unsigned int i;

    // PC: only the GL ES 2 backend has the units and the sampler uniforms the landscape program's blend needs (rq/es2's
    // shader: rq/vulkan and rq/metal have EnvMap's unit alone), so on the others a landscape material is drawn as any
    // other - the default render, its base layer everywhere
    {
        const char *backend = RQSelectedBackend();

        if (backend == NULL || strncmp(backend, "gles2", 5) != 0)
            return;
    }

    textures[0] = textureB;
    textures[1] = textureG;
    textures[2] = textureR;
    textures[3] = textureMask;

    // PC: units 1 to 4, TerrainLayerB, G, R and TerrainMask (RQES2Shader.cpp binds the names); unit 0 is the draw's
    // own texture, the base layer
    for (i = 0; i < 4; i++)
    {
        if (textures[i] != NULL)
            ((RQTexture *)textures[i])->Select(1 + i);
    }

    flags = EmuShader::EvaluateFlags(hasNormals);
    shader = GetTerrainProgram(flags);

    emu_CustomShaderSet(shader);
    // PC: a selection, as the closet's programs get when they're assigned: the matrices go with it
    shader->Select(true);

    emu_CustomShaderUniform(shader, SCV_TerrainTile, 1, &tile);
    emu_CustomShaderUniform(shader, SCV_TerrainMaskAlpha, 1, &maskAlpha);
    emu_CustomShaderUniform(shader, SCV_TerrainBlendMode, 1, &mode);
}

void emu_ResetTerrainLayers()
{
    // PC: the builder's own program for the next draw (AssignShader picks it again, curAssignedShader being NULL); the
    // four textures stay selected in their units, and a draw that doesn't sample them doesn't care
    emu_CustomShaderSet(NULL);
}
