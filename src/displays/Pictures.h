#pragma once

#include <Arduino_GFX_Library.h>
#include <Loriini.h>

// The still pictures, drawn into a canvas the size of a display

// The Jaisor logo, half of it: the emblem, or the name that goes to the right of it (Logo.cpp)
void PICTURE_drawLogo(Arduino_GFX &gfx, bool emblem);

// How to reach the device: the network it joined and its address, or in setup mode the access point to
// join, its password and the address to open
void PICTURE_drawNetwork(Arduino_GFX &gfx, const network_info_t &network, bool setupMode);

// To check the wiring with: which display it is, which way is up, and red, green and blue to check the colors.
// Leaves the rim free for the moving dot (CDisplays).
void PICTURE_drawTest(Arduino_GFX &gfx, const char *name);
