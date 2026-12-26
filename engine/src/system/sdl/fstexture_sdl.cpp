/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as 
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of 
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *  See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>. 
 * 
 */

#include "fstexture_sdl.h"

#include <cstring>
#include <format>

#include "fs-utils/log/log.h"

namespace fs_eng {

namespace {

/*!
 * Copy an integer source rect into a floating point rect (SDL3 render API).
 */
SDL_FRect toFRect(int x, int y, int width, int height) {
    return SDL_FRect{static_cast<float>(x), static_cast<float>(y),
                     static_cast<float>(width), static_cast<float>(height)};
}

/*!
 * The game is made of pixel art: prevent SDL3 from using its default
 * linear filtering which would blur every sprite.
 */
void setNearestScaling(SDL_Texture *pTexture) {
    SDL_SetTextureScaleMode(pTexture, SDL_SCALEMODE_NEAREST);
}

}

/*!
 * @brief 
 * @param pRenderer 
 */
FSTextureSDL::FSTextureSDL(SDL_Renderer *pRenderer) {
    pRenderer_ = pRenderer;
    pSurface_ = nullptr;
    pTexture_ = nullptr;
    pPalette_ = nullptr;
    width_ = 0;
    height_ = 0;
}

/*!
 * @brief 
 */
FSTextureSDL::~FSTextureSDL() {
    freeSurface();
    freeTexture();
    pRenderer_ = nullptr;
}

/*!
 * @brief 
 */
void FSTextureSDL::freeSurface() {
    if( pSurface_ != NULL ) {
        SDL_DestroySurface(pSurface_);
        pSurface_ = NULL;
        width_ = 0;
        height_ = 0;
    }

    if (pPalette_ != nullptr) {
        SDL_DestroyPalette(pPalette_);
        pPalette_ = nullptr;
    }
}

/*!
 * @brief 
 */
void FSTextureSDL::freeTexture() {
    if( pTexture_ != NULL ) {
        SDL_DestroyTexture( pTexture_ );
        pTexture_ = NULL;
    }
}

/*!
 * @brief 
 * @param src 
 * @param dst 
 * @param width 
 * @param height 
 */
void FSTextureSDL::render(Point2D src, Point2D dst, int width, int height) {
    //Set rendering space and render to screen
    SDL_FRect renderQuad = toFRect(dst.x, dst.y, width, height);
    SDL_FRect tileQuad = toFRect(src.x, src.y, width, height);
    SDL_RenderTexture( pRenderer_, pTexture_, &tileQuad, &renderQuad );
}

void FSTextureSDL::renderStretch(Point2D src, Point2D dst, int width, int height, int ratio) {
    //Set rendering space and render to screen
    SDL_FRect renderQuad = toFRect(dst.x, dst.y, width * ratio, height * ratio);
    SDL_FRect tileQuad = toFRect(src.x, src.y, width, height);
    SDL_RenderTexture( pRenderer_, pTexture_, &tileQuad, &renderQuad );
}

/*!
 * Render a texture clip to a destination rect and position with possible ratio and horizontal flip.
 * @param src Origin of the clip in source texture
 * @param dst Position on the screen to copy the texture
 * @param destWidth Width of destination
 * @param destHeight Height of destination
 * @param ratio A multiplication factor that change the size of destination rect
 * @param flipped True means to flip the texture in horizontal
 */
void FSTextureSDL::renderExtended(Point2D src, Point2D dst, int width, int height, int ratio, bool flipped) {
    //Set rendering space and render to screen
    SDL_FRect renderQuad = toFRect(dst.x, dst.y, width * ratio, height * ratio);
    SDL_FRect tileQuad = toFRect(src.x, src.y, width, height);
    SDL_FlipMode flip = flipped ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    SDL_RenderTextureRotated( pRenderer_, pTexture_, &tileQuad, &renderQuad, 0, NULL, flip );
}

/*!
 * Render this texture as a whole to the target at position (0,0) and with the given size.
 * @param destWidth Width of destination
 * @param destHeight Height of destination
 */
void FSTextureSDL::renderFullTextureStrech(int destWidth, int destHeight) {
    //Set rendering space and render to screen
    SDL_FRect renderQuad = toFRect(0, 0, destWidth, destHeight);
    SDL_FRect tileQuad = toFRect(0, 0, width_, height_);
    SDL_RenderTexture( pRenderer_, pTexture_, &tileQuad, &renderQuad );
}

/*!
 * Create a texture with pixel format of RGBA8888 for a stream access.
 * @param width Width of the new texture
 * @param height Height of the new texture
 * @return true if creation is ok
 */
bool FSTextureSDL::createStreamingTexture(int width, int height) {
    freeTexture();
    
    pTexture_ = SDL_CreateTexture(pRenderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (pTexture_ == nullptr) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "createStreamingTexture", ("Critical error, Could create texture! SDL Error : %s", SDL_GetError()))
    } else {
        setNearestScaling(pTexture_);
    }

    width_ = width;
    height_ = height;

    return pTexture_ != nullptr;
}

/*!
 * Update the whole texture with the given pixels.
 * Pixels are expected to be index in the given color palette.
 * @param pixels 
 * @param colorPalette_ 
 * @return 
 */
bool FSTextureSDL::updateStreamingTexture(const uint8_t *pixels, const fs_eng::Palette &colorPalette) {
    int pitch;
    void *rawPixels;
    if (!SDL_LockTexture(pTexture_, nullptr, &rawPixels, &pitch)) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "updateStreamingTexture", ("Critical error, Could not lock texture! SDL Error : %s", SDL_GetError()))
        return false;
    }

    Uint32 *destPixels = static_cast<Uint32 *>(rawPixels);
    const SDL_PixelFormatDetails *pFormat = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888);
    const uint8_t *srcPixels = pixels;

    // The pitch is expressed in bytes and can be larger than the width
    const int pixelsPerRow = pitch / static_cast<int>(sizeof(Uint32));
    for (int y = 0; y < height_; y++) {
        for (int x = 0; x < width_; x++) {
            uint8_t index = srcPixels[y * width_ + x];
            fs_eng::FSColor color = colorPalette[index];
            destPixels[y * pixelsPerRow + x] = SDL_MapRGBA(pFormat, nullptr, color.r, color.g, color.b, color.a);
        }
    }

    SDL_UnlockTexture(pTexture_);

    return true;
}

/*!
 * @brief 
 * @param width 
 * @param height 
 * @return 
 */
void FSTextureSDL::createRenderTargetTexture(int width, int height) {
    freeTexture();

    pTexture_ = SDL_CreateTexture(pRenderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, width, height);
    if (pTexture_ == nullptr) {
        throw InitializationFailedException(std::format("Critical error, Could not create texture! SDL Error : %s", SDL_GetError()));
    }
    setNearestScaling(pTexture_);

    width_ = width;
    height_ = height;
}

/*!
 * Set this texture to be the target
 * @return true if operation succeeded
 */
bool FSTextureSDL::setAsRenderTarget() {
    if (!SDL_SetRenderTarget( pRenderer_, pTexture_ )) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "setAsRenderTarget", ("Critical error, Could not set target texture! SDL Error : %s", SDL_GetError()))
        return false;
    }

    return true;
}

/*!
 * Copy an array of pixel in the surface stored inside this class.
 * The surface is an 8 bits pixel so an empty palette is created.
 * @param srcPixels Array of pixel. Must be the same size as width and height
 * @param width Width of the surface
 * @param height Height of the surface
 * @param colorKey The index in the palette of the color key to use
 * @return True if import is ok
 */
bool FSTextureSDL::create8bitsSurfaceFromData(const uint8_t *srcPixels, int width, int height, uint8_t colorKey) {
    LOG(Log::k_FLG_GFX, "FSTextureSDL", "importSurface", ("Importing pixels in surface..."))
    bool res = true;
    // Initialize an indexed surface
    freeSurface();
    pSurface_ = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_INDEX8);
    if (pSurface_ == nullptr) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "importSurface", ("Critical error, Tileset surface could not be created! SDL Error : %s", SDL_GetError()))
        return false;
    }
    width_ = width;
    height_ = height;

    pPalette_ = SDL_CreatePalette(fs_eng::kPaletteMaxColor);
    if (pPalette_ == nullptr) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "importSurface", ("Critical error, Could not create palette! SDL Error : %s", SDL_GetError()))
        return false;
    }
    if (!SDL_SetSurfacePalette(pSurface_, pPalette_)) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "importSurface", ("Critical error, Could not set surface palette! SDL Error : %s", SDL_GetError()))
        return false;
    }

    if (SDL_MUSTLOCK(pSurface_) && !SDL_LockSurface(pSurface_)) {
        res = false;
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "importSurface", ("Critical error, Could not lock surface! SDL Error : %s", SDL_GetError()))
    }

    if (res) {
        Uint8 *dstPixels = (Uint8 *) (pSurface_->pixels);
        for (int y = 0; y < height; y++) {
            memcpy(dstPixels + y * pSurface_->pitch, srcPixels + y * width, width);
        }

        if (SDL_MUSTLOCK(pSurface_)) {
            SDL_UnlockSurface(pSurface_);
        }
    }
    // Set the color at given index in the palette as a transparent color
    SDL_SetSurfaceColorKey(pSurface_, true, colorKey);
    
    return res;
}

/*!
 * Sets a new palette. This texture must have been created with create8bitsSurfaceFromData().
 * @param palette A palette of color
 * @return True if everything is ok
 */
bool FSTextureSDL::setPalette(const fs_eng::Palette &palette) {
    SDL_Color sdlPalette[fs_eng::kPaletteMaxColor];
    size_t i = 0;

    for (const auto& color : palette) {
        sdlPalette[i].r = color.r;
        sdlPalette[i].g = color.g;
        sdlPalette[i].b = color.b;
        sdlPalette[i].a = 0xFF;
        i++;
    }

    SDL_Palette *pPalette = pSurface_ != nullptr ? SDL_GetSurfacePalette(pSurface_) : pPalette_;
    if (pPalette == nullptr) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "setPalette", ("Critical error, No palette available!"))
        return false;
    }

    if (!SDL_SetPaletteColors(pPalette, sdlPalette, 0, fs_eng::kPaletteMaxColor)) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "setPalette", ("Could not set palette with %i colors! SDL Error : %s", fs_eng::kPaletteMaxColor, SDL_GetError()))
        return false;
    }
    return true;
}

void FSTextureSDL::setColorInPalette(int index, fs_eng::FSColor color) {
    SDL_Color newColor {color.r, color.g, color.b, color.a};
    SDL_Palette *pPalette = pSurface_ != nullptr ? SDL_GetSurfacePalette(pSurface_) : pPalette_;
    if (pPalette == nullptr) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "setPalette", ("Critical error, No palette available!"))
        return;
    }

    if (!SDL_SetPaletteColors(pPalette, &newColor, index, 1)) {
        FSERR(Log::k_FLG_GFX, "FSTextureSDL", "setPalette", ("Could not set color in palette! SDL Error : %s", SDL_GetError()))
    }
}

/*!
 * @brief 
 * @return 
 */
bool FSTextureSDL::loadTextureFromSurface() {
    freeTexture();
    if (pSurface_) {
        pTexture_ = SDL_CreateTextureFromSurface(pRenderer_, pSurface_);
        if (pTexture_ == nullptr) {
            FSERR(Log::k_FLG_GFX, "FSTextureSDL", "loadTextureFromSurface", ("Critical error, Could create texture from surface! SDL Error : %s", SDL_GetError()))
        } else {
            setNearestScaling(pTexture_);
        }
    }
    return pTexture_ != nullptr;
}

/*!
 * Returns the color in the palette at the given index
 * @param index Index of the color in the palette
 * @param color Resulting color
 * @return True if color was found
 */
bool FSTextureSDL::getColorFromPalette(const int index, fs_eng::FSColor& color) {
    SDL_Palette *pPalette = pSurface_ != nullptr ? SDL_GetSurfacePalette(pSurface_) : pPalette_;
    if (pPalette == nullptr || index < 0 || index >= pPalette->ncolors) {
        return false;
    }

    SDL_Color sdlColor = pPalette->colors[index];
    color.r = sdlColor.r;
    color.g = sdlColor.g;
    color.b = sdlColor.b;
    color.a = sdlColor.a;
    
    return true;
}

/*!
 * Set the color factor for color modulation
 * @param color The color factor
 */
void FSTextureSDL::setColorModulation( fs_eng::FSColor color ) {
    //Modulate texture
    SDL_SetTextureColorMod( pTexture_, color.r, color.g, color.b );
}

}
