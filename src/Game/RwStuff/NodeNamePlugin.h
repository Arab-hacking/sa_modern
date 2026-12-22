// NodeNamePlugin.cpp's frame node name plugin. Android declares these where it calls them; this is their home.
#pragma once

#include <rwcore.h>

// a frame's name in the plugin, terminator included (name ours, not the original's (unconfirmed))
#define NODE_NAME_SIZE 24

RwBool NodeNamePluginAttach();
void SetFrameNodeName(RwFrame *pFrame, const char *pName);
const char *GetFrameNodeName(RwFrame *pFrame);
