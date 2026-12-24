#include "Draw.h"
// the original's file works out Camera.h's constants at startup (8546d0, #383)
#include "../Core/Camera.h"
#include "../FrontEnd/Frontend.h"

// The number left bare in this file (#4452) is ms_fFOV's 45.0f to start with, as Android has it. Named since: the wide
// screen aspect ratios (Draw.h)
#include "../skeleton/skeleton.h"
#include "sprite2d.h"

int32 CDraw::Drawn;
int32 CDraw::NotDrawn;
UInt8 CDraw::FadeValue;
UInt8 CDraw::FadeBlue;
UInt8 CDraw::FadeGreen;
UInt8 CDraw::FadeRed;
float CDraw::ms_fAspectRatio;
float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fLODDistance;
float CDraw::ms_fFOV = 45.0f;
float CDraw::ms_fViewScale = 1.0f;
// Android's Draw.cpp:19-22. Nothing on PC reads them, but the original's .bss has their 8 bytes at c3ef90-c3ef97,
// ahead of ms_fLODDistance (the precompiled header lays out the last defined first), which LINK 7.0 needs (#3736)
extern "C" int32 gnNumSimple;
extern "C" int32 gnNumMLO;
int32 gnNumSimple;
int32 gnNumMLO;

// The cutscene borders by the screen's shape, from ThirteenAG's GTASA.FusionFix (WidescreenFixesPack, GPLv3:
// Sprite2d.ixx's DrawBordersForWideScreen). On a 4:3 screen they leave 0.717 of the height, a window of 1.86 to 1, and
// the cutscenes' shots are made for it. Hor+ alone showed what's beside it as well (the set's edges, actors waiting)
#define CUTSCENE_WINDOW_HEIGHT (0.7f + 8.0f / 480.0f)  // of a 4:3 screen's height
#define CUTSCENE_WINDOW_ASPECT (DEFAULT_ASPECTRATIO / CUTSCENE_WINDOW_HEIGHT)
#define CUTSCENE_WINDOW_RAISE 18.0f  // the window's middle is this far above the screen's, in 480ths * 0.75 of 4:3
#define CUTSCENE_MIN_TOP_BORDER 0.2f  // of the bottom one's height
// FovScale's widest view across, 150 degrees, as half its tangent
#define FOV_SCALE_WIDEST 3.732f

CDraw::CutsceneFrame CDraw::GetCutsceneFrame()
{
    CutsceneFrame frame = {1.0f, 0.0f, 0.0f, 0.0f};
    const float wide = GetWideScreenScale();
    if (wide <= 1.0f)
        return frame;

    const float aspect = wide * DEFAULT_ASPECTRATIO;
    if (aspect > CUTSCENE_WINDOW_ASPECT)
    {
        // wider than the window: its whole height, with borders at the sides
        frame.viewScale = CUTSCENE_WINDOW_HEIGHT;
        frame.side = (1.0f - CUTSCENE_WINDOW_ASPECT / aspect) * 0.5f;
    }
    else
    {
        // its whole width, and a little more so that a border stays at the top
        const float window = aspect / CUTSCENE_WINDOW_ASPECT;
        const float raise = 0.75f * CUTSCENE_WINDOW_RAISE * aspect / 480.0f;
        const float zoom = MAX(1.0f, window + 2.0f * raise * (1.0f + CUTSCENE_MIN_TOP_BORDER) /
                                                  (1.0f - CUTSCENE_MIN_TOP_BORDER));
        const float middle = 0.5f - raise / zoom;
        const float half = window / zoom * 0.5f;
        frame.viewScale = zoom / wide;
        frame.top = MAX(middle - half, 0.0f);
        frame.bottom = MAX(1.0f - middle - half, 0.0f);
    }
    return frame;
}

void CDraw::SetFOV(float fFOV)
{
    ms_fFOV = fFOV;

    if (TheCamera.m_WideScreenOn)
        ms_fViewScale = GetCutsceneFrame().viewScale;
    else
    {
        ms_fViewScale = GetFovScalePercent() / 100.0f;
        // not past the widest view, unless the camera's own is
        const float across = CMaths::Tan(DEGTORAD(fFOV) * 0.5f) * GetWideScreenScale();
        if (ms_fViewScale > 1.0f && across * ms_fViewScale > FOV_SCALE_WIDEST)
            ms_fViewScale = MAX(1.0f, FOV_SCALE_WIDEST / across);
    }
}

// Widescreen (#5554, always on: the user, 2026-12-10): 4:3, from which the vertical field of view is worked out,
// cutscene borders or not; the screen's extra width is GetWideScreenScale's. PC gave 16:9 with Display Setup's
// Widescreen row on (its Vert- world) and squashed the picture to 5:4 under the cutscene borders with it off. The row
// is gone (Menus.cpp); m_PrefsUseWideScreen stays in the settings (sa.ini's Widescreen), as PC's format had it, and is ignored
float CDraw::CalculateAspectRatio()
{
    ms_fAspectRatio = DEFAULT_ASPECTRATIO;
    return ms_fAspectRatio;
}

float CDraw::GetWideScreenScale()
{
    if (RsGlobal.screenWidth <= 0 || RsGlobal.screenHeight <= 0)
        return 1.0f;

    return (float)RsGlobal.screenWidth / RsGlobal.screenHeight / DEFAULT_ASPECTRATIO;
}

float HudWideScreenScale()
{
    // the 2D transform is on (CSprite2d::BeginCentred43): what's drawn is laid out stretched, as PC's, and the
    // transform makes it 4:3, so nothing is narrowed twice
    if (CSprite2d::ms_bCentred43)
        return 1.0f;

    const float scale = CDraw::GetWideScreenScale();
    return scale > 1.0f ? scale : 1.0f;
}
