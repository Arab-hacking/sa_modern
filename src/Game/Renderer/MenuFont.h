// The menus' vector font: not PC's. When the game's folder has a TrueType or OpenType font in fonts/, the front end (the
// main and pause menus, their settings, statistics, briefs, map and its legend, and the save and load screens and
// messages) is drawn with it. Everything else (the HUD, subtitles, area and vehicle names, help boxes, the scripts'
// shop menus) stays CFont's fonts.txd, and so do the menus when there's no font.
//
// It isn't a second text system. CFont still does the layout: the wrapping, the alignment, the `~r~` tokens, the drop
// shadow and the edge, and the button sprites. CFont asks this class for two things only: how wide a character is, and
// to draw one, with the CFontRenderState the string was queued with (the colour the tokens have made it, the scale, the
// edge). So a menu's CFont calls need no change, and each string keeps the font it was printed with even when it's
// drawn later (CFont's text is buffered).
//
// What's the front end's is said by a CMenuFontScope in the function that draws or measures it.
#pragma once

#include "font.h"

class CMenuFont
{
public:
    // the font in fonts/, when there's one (CFont::Initialise), and let go of (CFont::Shutdown)
    static void Initialise();
    static void Shutdown();

    // whether text printed or measured now is the vector font's: there's one, inside a CMenuFontScope
    static bool IsActive() { return ms_bLoaded && ms_nScopes > 0; }

    // A character's width at these scales, over ScaleX: what CFont's Size[].x is for its own fonts. Character is the
    // text's code less ' ', as CFont's functions take it, and Style and ExtraFont are CFontDetails' (SetFontStyle)
    static float GetCharacterWidth(uint8 Character, uint8 Style, uint8 ExtraFont, float ScaleX, float ScaleY);

    // before a string is queued with these settings: its glyphs are rasterised, so that the texture is uploaded once
    // for all of them. It may draw the text queued so far
    static void PrepareString(const CFontDetails &Details, const char *pStart, const char *pEnd);

    // the glyphs' texture, for the characters that follow
    static void SetRenderState();
    // a character at the text's X and Y (CFont::PrintChar's), added to CSprite2d's buffer
    static void PrintChar(const CFontRenderState &State, float X, float Y, uint8 Character);

private:
    friend class CMenuFontScope;
    static bool ms_bLoaded;
    static int32 ms_nScopes;
};

// while one lives, CFont's text is the menus'
class CMenuFontScope
{
public:
    CMenuFontScope() { CMenuFont::ms_nScopes++; }
    ~CMenuFontScope() { CMenuFont::ms_nScopes--; }
};
