/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2010, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "system_sdl.h"

#ifdef HAVE_SDL_MIXER

#include "mixer/sdlmixeraudio.h"

#endif // HAVE_SDL_MIXER

#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <format>
#include <string>
#include "utf8.h"

#include "fs-engine/appcontext.h"
#include "fs-engine/config.h"
#include "fs-engine/sound/audio.h"
#include "fs-utils/io/file.h"
#include "fs-utils/log/log.h"
#include "fstexture_sdl.h"

namespace fs_eng {

const int SystemSDL::kCursorWidth = 24;

SystemSDL::SystemSDL() {
    keyModState_ = 0;

    pCursorTexture_ = nullptr;
    pWindow_ = nullptr;
    pRenderer_ = nullptr;
    pGameTexture_ = nullptr;
    viewportRect_ = {0, 0, 0, 0};
    nativeAspectRatio_ = false;
    gameHeight_ = fs_eng::kScreenHeight;
    gameWidth_ = fs_eng::kScreenWidth;
}

SystemSDL::~SystemSDL() {
    if (pCursorTexture_) {
        SDL_DestroyTexture(pCursorTexture_);
        pCursorTexture_ = nullptr;
    }

    if (audio_) {
        audio_->quit();
    }

    if (pGameTexture_) {
        SDL_DestroyTexture(pGameTexture_);
        pGameTexture_ = nullptr;
    }

    if (pRenderer_) {
        SDL_DestroyRenderer(pRenderer_);
        pRenderer_ = nullptr;
    }

    if (pWindow_) {
        SDL_DestroyWindow( pWindow_ );
        pWindow_ = nullptr;
    }

    SDL_Quit();
}

void SystemSDL::initialize(bool fullscreen) {
    LOG(Log::k_FLG_INFO, "SystemSDL", "initialize", ("initializing System SDL"))

    if (!SDL_Init( SDL_INIT_VIDEO )) {
        throw InitializationFailedException(std::format("Critical error, SDL could not be initialized! SDL Error :  {}", SDL_GetError()));
    }

    pWindow_ = createWindow(fullscreen);

    if (pWindow_ == nullptr) {
        throw InitializationFailedException(std::format("Critical error, SDL could not be initialized! SDL Error :  {}", SDL_GetError()));
    }

    pRenderer_ = SDL_CreateRenderer(pWindow_, nullptr);
    if (pRenderer_ == nullptr) {
        throw InitializationFailedException(std::format("Critical error, SDL could not be initialized! SDL Error :  {}", SDL_GetError()));
    }
    SDL_SetRenderVSync(pRenderer_, 1);

    // initialize the screen to black
    SDL_SetRenderDrawColor(pRenderer_, 0, 0, 0, 255);
    SDL_RenderClear(pRenderer_);

    // Create offscreen game texture and calculate viewport
    calculateGameViewport();
    recreateGameTexture();

    SDL_SetWindowResizable(pWindow_, false);

    if (!loadCursorSprites()) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "initialize", ("Could not load the cursor sprites, using the default SDL cursor"))
    } else {
        SDL_HideCursor();
    }
    // At first the cursor is hidden
    hideCursor();
    useMenuCursor();

    // Audio initialization
#ifdef HAVE_SDL_MIXER
    audio_ = std::make_unique<SdlMixerAudio>();
#else
    audio_ = std::make_unique<DefaultAudio>();
#endif

    if (!audio_->init()) {
        FSINFO(Log::k_FLG_SND, "SystemSDL", "Init", ("Couldn't initialize Sound System : no sound will be played."))
    }

    // Be sure that we don't receive unusefull text events
    // TextInput are activated when user clicks in a textfield
    SDL_StopTextInput(pWindow_);
}

SDL_Window * SystemSDL::createWindow(bool fullscreen) {
    SDL_Window *sdlWindow = nullptr;
    if (fullscreen) {
        sdlWindow = SDL_CreateWindow("Freesynd",
                             0, 0,
                             SDL_WINDOW_FULLSCREEN);
    } else {
        sdlWindow = SDL_CreateWindow("Freesynd",
                          fs_eng::kScreenWidth * 2, fs_eng::kScreenWidth * 3 / 2,
                          0);
    }

    return sdlWindow;
}

void SystemSDL::showError(const char *errorMsg) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,
                                "Error in Freesynd",
                                errorMsg,
                                pWindow_);
    FSERR(Log::k_FLG_IO, "SystemSDL", "showError", (errorMsg));
}

/*!
 * Clear the screen with the black color.
 * @return True if ok.
 */
bool SystemSDL::clearScreen() {
    SDL_SetRenderDrawColor(pRenderer_, 0x00, 0x00, 0x00, 0xFF);
    return SDL_RenderClear(pRenderer_);
}

void SystemSDL::updateScreen() {
    if (cursor_visible_) {
        SDL_FRect dst;

        dst.x = static_cast<float>(cursor_x_ - cursor_hs_x_);
        dst.y = static_cast<float>(cursor_y_ - cursor_hs_y_);
        dst.w = dst.h = static_cast<float>(kCursorWidth);

        SDL_FRect srcRect { static_cast<float>(cursor_rect_.x), static_cast<float>(cursor_rect_.y),
                            static_cast<float>(cursor_rect_.w), static_cast<float>(cursor_rect_.h) };
        SDL_RenderTexture( pRenderer_, pCursorTexture_, &srcRect, &dst );
        update_cursor_ = false;
    }

    // Switch to the screen, clear to black (fills letterbox borders), then
    // blit the game texture stretched to the 4:3 integer-scaled viewport
    SDL_SetRenderTarget(pRenderer_, nullptr);
    SDL_SetRenderDrawColor(pRenderer_, 0, 0, 0, 255);
    SDL_RenderClear(pRenderer_);
    SDL_FRect viewport {
        static_cast<float>(viewportRect_.x), static_cast<float>(viewportRect_.y),
        static_cast<float>(viewportRect_.w), static_cast<float>(viewportRect_.h) };
    SDL_RenderTexture(pRenderer_, pGameTexture_, nullptr, &viewport);

    SDL_RenderPresent(pRenderer_);

    // Restore game texture as render target for the next frame
    SDL_SetRenderTarget(pRenderer_, pGameTexture_);
}

bool SystemSDL::resetRenderTarget() {
    // Restore to the game texture (not the screen), so all rendering
    // continues into the offscreen buffer
    if (!SDL_SetRenderTarget(pRenderer_, pGameTexture_)) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "resetRenderTarget", ("Critical error, Could not reset target texture! SDL Error : %s", SDL_GetError()))
        return false;
    }

    return true;
}

void SystemSDL::calculateGameViewport() {
    int winW, winH;
    SDL_GetWindowSize(pWindow_, &winW, &winH);

    if (nativeAspectRatio_) {
        // Gameplay: use the largest integer scale N where N*640 <= winW and N*400 <= winH.
        // Expand the game texture to fill the full window in both directions:
        // gameWidth = winW / N, gameHeight = winH / N (both >= their respective kScreen* minimums).
        int n = g_Ctx.getScaleFactor();
        if (n <= 0) {
            bool isFullscreen = (SDL_GetWindowFlags(pWindow_) & SDL_WINDOW_FULLSCREEN) != 0;
            if (isFullscreen) {
                // Default to ~2x at 1440p: use 1.5x native resolution as base unit
                // (960×600), yielding n=1 at 720p/1080p, n=2 at 1440p, n=3 at 4K.
                n = std::min(winW / (fs_eng::kScreenWidth * 3 / 2),
                             winH / (fs_eng::kScreenHeight * 3 / 2));
            } else {
                n = 2; // Default 2x scale in windowed mode
            }
        }
        if (n < 1) n = 1;
        gameWidth_  = winW / n;
        gameHeight_ = winH / n;
        viewportRect_ = {0, 0, n * gameWidth_, n * gameHeight_};
    } else {
        // Menus: original 320x200 was displayed on a 4:3 CRT, equivalent to
        // 640x480 in our doubled coordinate space. Stretch 400 source rows to
        // 480 display rows to replicate the CRT pixel aspect ratio.
        gameWidth_  = fs_eng::kScreenWidth;
        gameHeight_ = fs_eng::kScreenHeight;
        int targetH = fs_eng::kScreenWidth * 3 / 4; // 480
        int n = std::min(winW / fs_eng::kScreenWidth, winH / targetH);
        if (n < 1) n = 1;
        int scaledW = n * fs_eng::kScreenWidth;
        int scaledH = n * targetH;
        viewportRect_ = {(winW - scaledW) / 2, (winH - scaledH) / 2, scaledW, scaledH};
    }
}

void SystemSDL::recreateGameTexture() {
    if (pGameTexture_) {
        SDL_DestroyTexture(pGameTexture_);
        pGameTexture_ = nullptr;
    }
    pGameTexture_ = SDL_CreateTexture(pRenderer_, SDL_PIXELFORMAT_RGBA8888,
                                      SDL_TEXTUREACCESS_TARGET,
                                      gameWidth_, gameHeight_);
    if (pGameTexture_ == nullptr) {
        throw InitializationFailedException(std::format("Critical error, could not create game texture! SDL Error: {}", SDL_GetError()));
    }
    SDL_SetTextureScaleMode(pGameTexture_, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderTarget(pRenderer_, pGameTexture_);
}

void SystemSDL::setNativeAspectRatio(bool native) {
    int oldGameWidth  = gameWidth_;
    int oldGameHeight = gameHeight_;
    nativeAspectRatio_ = native;
    calculateGameViewport();
    if (gameWidth_ != oldGameWidth || gameHeight_ != oldGameHeight) {
        recreateGameTexture();
    }
}

Point2D SystemSDL::windowToGame(int x, int y) const {
    if (viewportRect_.w == 0 || viewportRect_.h == 0) {
        return {x, y};
    }
    int gx = (x - viewportRect_.x) * gameWidth_  / viewportRect_.w;
    int gy = (y - viewportRect_.y) * gameHeight_ / viewportRect_.h;
    gx = std::clamp(gx, 0, gameWidth_  - 1);
    gy = std::clamp(gy, 0, gameHeight_ - 1);
    return {gx, gy};
}

/*!
 * Set the viewport
 * @param x Origin of the viewport on the screen
 * @param y Origin of the viewport on the screen
 * @param width Width of the viewport
 * @param height Height of the viewport
 * @return True if setting the viewport is ok
 */
bool SystemSDL::setViewport(int x, int y, int width, int height) {
    SDL_Rect rect {x, y, width, height};
    if (!SDL_SetRenderViewport(pRenderer_, &rect)) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "setViewport", ("Critical error, Could not set viewport! SDL Error : %s", SDL_GetError()))
        return false;
    }

    return true;
}
    
/*!
 * Reset the viewport to the default one
 * @return True if ok
 */
bool SystemSDL::resetViewport() {
    if (!SDL_SetRenderViewport(pRenderer_, nullptr)) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "resetViewport", ("Critical error, Could not reset viewport! SDL Error : %s", SDL_GetError()))
        return false;
    }

    return true;
}

/*!
 * Using the key code parameter, verify if the given key is a function key (ie
 * a not printable key) returns the corresponding entry in the KeyFunc enumeration.
 * \returns If key code is not a function key, returns KEY_UNKNOWN.
 */
void SystemSDL::fillKeyEvent(SDL_Keycode keyCode, int keyMods, FS_Event &evtOut) {
    evtOut.type = EVT_KEY_DOWN;
    FS_Key key;
    key.keyCode = kKeyCode_Unknown;
    switch(keyCode) {
        case SDLK_ESCAPE: key.keyCode = kKeyCode_Escape; break;
        case SDLK_BACKSPACE: key.keyCode = kKeyCode_Backspace;break;
        case SDLK_SPACE: key.keyCode = kKeyCode_Space;break;
        case SDLK_RETURN: key.keyCode = kKeyCode_Return; break;
        case SDLK_DELETE: key.keyCode = kKeyCode_Delete;break;
        case SDLK_UP: key.keyCode = kKeyCode_Up;break;
        case SDLK_DOWN: key.keyCode = kKeyCode_Down;break;
        case SDLK_RIGHT: key.keyCode = kKeyCode_Right;break;
        case SDLK_LEFT: key.keyCode = kKeyCode_Left;break;
        case SDLK_INSERT: key.keyCode = kKeyCode_Insert;break;
        case SDLK_HOME: key.keyCode = kKeyCode_Home;break;
        case SDLK_END: key.keyCode = kKeyCode_End;break;
        case SDLK_PAGEUP: key.keyCode = kKeyCode_PageUp;break;
        case SDLK_PAGEDOWN: key.keyCode = kKeyCode_PageDown;break;
        case SDLK_F1: case SDLK_F2: case SDLK_F3: case SDLK_F4:
        case SDLK_F5: case SDLK_F6: case SDLK_F7: case SDLK_F8:
        case SDLK_F9: case SDLK_F10: case SDLK_F11: case SDLK_F12:
            key.keyCode = static_cast < FS_KeyCode > (kKeyCode_F1 + (keyCode - SDLK_F1));
            break;
        case SDLK_0:case SDLK_1:case SDLK_2:case SDLK_3:case SDLK_4:
            key.keyCode = static_cast < FS_KeyCode > (kKeyCode_0 + (keyCode - SDLK_0));
            break;
        case SDLK_A: case SDLK_B: case SDLK_C: case SDLK_D: case SDLK_E:
        case SDLK_F: case SDLK_G: case SDLK_H: case SDLK_I: case SDLK_J:
        case SDLK_K: case SDLK_L: case SDLK_M: case SDLK_N: case SDLK_O:
        case SDLK_P: case SDLK_Q: case SDLK_R: case SDLK_S: case SDLK_T:
        case SDLK_U: case SDLK_V: case SDLK_W: case SDLK_X: case SDLK_Y:
        case SDLK_Z:
            key.keyCode = static_cast < FS_KeyCode > (kKeyCode_A + (keyCode - SDLK_A));
            break;
        case SDLK_TAB: key.keyCode = kKeyCode_Tab; break;
        case SDLK_KP_PLUS: key.keyCode = kKeyCode_Plus; break;
        case SDLK_KP_MINUS: key.keyCode = kKeyCode_Minus; break;
        default:
            // unused key
            break;
    }

    evtOut.key.key = key;
    evtOut.key.keyMods = keyMods;
}

//! Pumps an event from the event queue
/*!
 * Watch the event queue and dispatch events.
 * - keyboard events : when a modifier key is pressed,
 * the system does not dispatch the event to the application:
 * it stores the key state and then passes the complete state
 * when a regular key is pressed. So that the application knows
 * if multiple modifier keys are pressed at the same time (ie Ctrl/Shift)
 */
bool SystemSDL::pumpEvents(FS_Event &evtOut) {
    SDL_Event evtIn;

    evtOut.type = EVT_NONE;

    if (SDL_PollEvent(&evtIn)) {
        switch (evtIn.type) {
        case SDL_EVENT_QUIT:
            evtOut.quit.type = EVT_QUIT;
            break;
        case SDL_EVENT_TEXT_INPUT:
            {
            evtOut.key.type = EVT_KEY_DOWN;
            evtOut.key.key.keyCode = kKeyCode_Text;
            // ensure we have only one character in the event as SDL_EVENT_TEXT_INPUT can have a long text
            // which should not be the case in our game
            std::string text(evtIn.text.text);
            char *w = text.data();
            evtOut.key.key.codePoint = utf8::next(w, text.data() + text.size());
            evtOut.key.keyMods = keyModState_;
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            {
            // Check if key pressed is a modifier
            switch(evtIn.key.key) {
                case SDLK_RSHIFT:
                    keyModState_ = keyModState_ | KMD_RSHIFT;
                    break;
                case SDLK_LSHIFT:
                    keyModState_ = keyModState_ | KMD_LSHIFT;
                    break;
                case SDLK_RCTRL:
                    keyModState_ = keyModState_ | KMD_RCTRL;
                    break;
                case SDLK_LCTRL:
                    keyModState_ = keyModState_ | KMD_LCTRL;
                    break;
                case SDLK_RALT:
                    keyModState_ = keyModState_ | KMD_RALT;
                    break;
                case SDLK_LALT:
                    keyModState_ = keyModState_ | KMD_LALT;
                    break;
                default:
                    // We pass the event only if it's not a allowed modifier key
                    // Plus, the application receives event only when key is pressed
                    // not released.
                    fillKeyEvent(evtIn.key.key, keyModState_, evtOut);
                    break;
                } // end switch
            } // end case SDL_EVENT_KEY_DOWN
            break;
        case SDL_EVENT_KEY_UP:
            {
            switch(evtIn.key.key) {
                case SDLK_RSHIFT:
                    keyModState_ = keyModState_ & ~KMD_RSHIFT;
                    break;
                case SDLK_LSHIFT:
                    keyModState_ = keyModState_ & ~KMD_LSHIFT;
                    break;
                case SDLK_RCTRL:
                    keyModState_ = keyModState_ & ~KMD_RCTRL;
                    if (!(keyModState_ & KMD_CTRL)) {
                        evtOut.key.type = EVT_KEY_UP;
                        evtOut.key.key.keyCode = kKeyCode_Ctrl;
                        evtOut.key.keyMods = keyModState_;
                    }
                    break;
                case SDLK_LCTRL:
                    keyModState_ = keyModState_ & ~KMD_LCTRL;
                    if (!(keyModState_ & KMD_CTRL)) {
                        evtOut.key.type = EVT_KEY_UP;
                        evtOut.key.key.keyCode = kKeyCode_Ctrl;
                        evtOut.key.keyMods = keyModState_;
                    }
                    break;
                case SDLK_RALT:
                    keyModState_ = keyModState_ & ~KMD_RALT;
                    break;
                case SDLK_LALT:
                    keyModState_ = keyModState_ & ~KMD_LALT;
                    break;
                default:
                    fillKeyEvent(evtIn.key.key, keyModState_, evtOut);
                    evtOut.type = EVT_KEY_UP;
                    break;
            }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            {
            Point2D p = windowToGame(static_cast<int>(evtIn.button.x), static_cast<int>(evtIn.button.y));
            evtOut.button.type = EVT_MSE_UP;
            evtOut.button.x = p.x;
            evtOut.button.y = cursor_y_ = p.y;
            evtOut.button.button = evtIn.button.button;
            evtOut.button.keyMods = keyModState_;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            {
            Point2D p = windowToGame(static_cast<int>(evtIn.button.x), static_cast<int>(evtIn.button.y));
            evtOut.button.type = EVT_MSE_DOWN;
            evtOut.button.x = p.x;
            evtOut.button.y = cursor_y_ = p.y;
            evtOut.button.button = evtIn.button.button;
            evtOut.button.keyMods = keyModState_;
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            {
            update_cursor_ = true;
            evtOut.motion.type = EVT_MSE_MOTION;
            evtOut.motion.state = static_cast<uint32_t>(evtIn.motion.state);
            evtOut.motion.keyMods = keyModState_;
            if (SDL_GetWindowRelativeMouseMode(pWindow_)) {
                // In relative mode: report a fake absolute position = centre +
                // scaled delta.  The game code computes delta as (point -
                // last_motion_), and last_motion_ is reset to centre after each
                // panning step, so this transparently delivers the raw delta
                // without any screen-edge or Dock friction.
                // Store the untruncated float deltas so the game can use them
                // with a sub-pixel accumulator for perfectly smooth scrolling.
                float scaleX = viewportRect_.w > 0
                    ? (float)gameWidth_  / (float)viewportRect_.w : 1.0f;
                float scaleY = viewportRect_.h > 0
                    ? (float)gameHeight_ / (float)viewportRect_.h : 1.0f;
                lastRelX_ = evtIn.motion.xrel * scaleX;
                lastRelY_ = evtIn.motion.yrel * scaleY;
                evtOut.motion.x = gameWidth_  / 2 + (int)lastRelX_;
                evtOut.motion.y = gameHeight_ / 2 + (int)lastRelY_;
            } else {
                lastRelX_ = 0.0f;
                lastRelY_ = 0.0f;
                Point2D p = windowToGame(static_cast<int>(evtIn.motion.x), static_cast<int>(evtIn.motion.y));
                evtOut.motion.x = cursor_x_ = p.x;
                evtOut.motion.y = cursor_y_ = p.y;
            }
            }
            break;
        default:
            break;
        }
    }

    return evtOut.type != EVT_NONE;
}

void SystemSDL::delay(uint32_t msec) {
    SDL_Delay(msec);
}

uint32_t SystemSDL::getTicks() {
    return static_cast<uint32_t>(SDL_GetTicks());
}

bool like(int a, int b) {
    return a == b || a == b - 1 || a == b + 1;
}

/*!
 * Draw a point on the screen at given position
 * @param position 
 * @param color 
 */
/*!
 * Sets the color used by the drawing primitives.
 * The colors coming from the game palettes have no meaningful alpha value
 * (it is usually 0), and SDL3 multiplies the draw color by its alpha, so a
 * primitive drawn with such a color would be invisible on accelerated
 * renderers. The game primitives are always opaque (SDL2 ignored the alpha
 * channel), so the alpha is forced here.
 * @param color The color to use
 */
void SystemSDL::setDrawColor(fs_eng::FSColor color) {
    SDL_SetRenderDrawColor(pRenderer_, color.r, color.g, color.b, 0xFF);
}

void SystemSDL::drawPoint (Point2D position, fs_eng::FSColor color) {
    setDrawColor(color);
    SDL_RenderPoint(pRenderer_, static_cast<float>(position.x), static_cast<float>(position.y));
}

/*!
 * Draw a vertical line with given length and color
 * @param start The starting point of the line
 * @param length The length of the line
 * @param color Color of the line
 */
void SystemSDL::drawVLine(Point2D start, int length, fs_eng::FSColor color) {
    setDrawColor(color);
    SDL_RenderLine( pRenderer_, static_cast<float>(start.x), static_cast<float>(start.y),
                    static_cast<float>(start.x), static_cast<float>(start.y + length) );
}

/*!
 * Draw a horizontal line with given length and color
 * @param start The starting point of the line
 * @param length The length of the line
 * @param color Color of the line
 */
void SystemSDL::drawHLine(Point2D start, int length, fs_eng::FSColor color) {
    setDrawColor(color);
    SDL_RenderLine( pRenderer_, static_cast<float>(start.x), static_cast<float>(start.y),
                    static_cast<float>(start.x + length), static_cast<float>(start.y) );
}

/*!
 * Draw a vertical line of the given length which is composed of segments of dashLength and space of same size.
 * @param start The starting point of the line
 * @param length The length of the line
 * @param dashLength This is the length of a segment. Drawn segments and not drawn segment have the same size
 * @param dashOffset This value is used to animate the dashline. Its maximum is twice of dashLength.
 * @param color Color of the line
 */
void SystemSDL::drawDashedVLine(Point2D start, int length, int dashLength, int dashOffset, fs_eng::FSColor color) {
    // dashOffset cannot be longer than 2 times the length of a segment
    // knowing that drawn and non drawn segments are equals
    dashOffset %= 2 * dashLength;
    Point2D end = start.add(0, length);

    setDrawColor(color);
   
    Point2D segmentStart = start;
    Point2D segmentEnd = start;

    if (dashOffset <= dashLength) {
        segmentEnd.y += dashOffset;
    } else {
        segmentStart.y += (dashOffset - dashLength);
        segmentEnd.y = (segmentStart.y + dashLength);
    }
    SDL_RenderLine(pRenderer_, static_cast<float>(segmentStart.x), static_cast<float>(segmentStart.y),
                   static_cast<float>(segmentEnd.x), static_cast<float>(segmentEnd.y));
    // distance done is the accumulation of draw segment and non drawn segment
    int distanceDone = dashOffset;

    int i=0;
    while (distanceDone < length && i < 100) {
        if (segmentEnd.y + dashLength > end.y) {
            break;
        }
        segmentStart.y = segmentEnd.y + dashLength;
        segmentEnd.y = (segmentStart.y + dashLength > end.y) ? end.y : segmentStart.y + dashLength;
        SDL_RenderLine(pRenderer_, static_cast<float>(segmentStart.x), static_cast<float>(segmentStart.y),
                       static_cast<float>(segmentEnd.x), static_cast<float>(segmentEnd.y));
        distanceDone += dashLength + (segmentEnd.y - segmentStart.y);
        i++;
    }
}

/*!
 * Draw a horizontal line of the given length which is composed of segments of dashLength and space of same size.
 * @param start The starting point of the line
 * @param length The length of the line
 * @param dashLength This is the length of a segment. Drawn segments and not drawn segment have the same size
 * @param dashOffset This value is used to animate the dashline. Its maximum is twice of dashLength.
 * @param color Color of the line
 */
void SystemSDL::drawDashedHLine(Point2D start, int length, int dashLength, int dashOffset, fs_eng::FSColor color) {
    // dashOffset cannot be longer than 2 times the length of a segment
    // knowing that drawn and non drawn segments are equals
    dashOffset %= 2 * dashLength;
    Point2D end = start.add(length, 0);

    setDrawColor(color);
   
    Point2D segmentStart = start;
    Point2D segmentEnd = start;

    if (dashOffset <= dashLength) {
        segmentEnd.x += dashOffset;
    } else {
        segmentStart.x += (dashOffset - dashLength);
        segmentEnd.x = (segmentStart.x + dashLength);
    }
    SDL_RenderLine(pRenderer_, static_cast<float>(segmentStart.x), static_cast<float>(segmentStart.y),
                   static_cast<float>(segmentEnd.x), static_cast<float>(segmentEnd.y));
    // distance done is the accumulation of draw segment and non drawn segment
    int distanceDone = dashOffset;

    int i=0;
    while (distanceDone < length && i < 100) {
        if (segmentEnd.x + dashLength > end.x) {
            break;
        }
        segmentStart.x = segmentEnd.x + dashLength;
        segmentEnd.x = (segmentStart.x + dashLength > end.x) ? end.x : segmentStart.x + dashLength;
        SDL_RenderLine(pRenderer_, static_cast<float>(segmentStart.x), static_cast<float>(segmentStart.y),
                       static_cast<float>(segmentEnd.x), static_cast<float>(segmentEnd.y));
        distanceDone += dashLength + (segmentEnd.x - segmentStart.x);
        i++;
    }
}

/*!
 * Draw a line from start to end points with given color.
 * @param start 
 * @param end 
 * @param color 
 */
void SystemSDL::drawLine(Point2D start, Point2D end, fs_eng::FSColor color) {
    setDrawColor(color);
    SDL_RenderLine( pRenderer_, static_cast<float>(start.x), static_cast<float>(start.y),
                    static_cast<float>(end.x), static_cast<float>(end.y) );
}

/*!
 * Draw a rect with given color
 * @param pos
 * @param width 
 * @param height 
 * @param color 
 */
void SystemSDL::drawRect(Point2D pos, int width, int height, fs_eng::FSColor color) {
    SDL_FRect outlineRect = { static_cast<float>(pos.x), static_cast<float>(pos.y),
                              static_cast<float>(width), static_cast<float>(height)};
    setDrawColor(color);
    SDL_RenderRect( pRenderer_, &outlineRect );
}

/*!
 * Draw a rect filled with given color
 * @param pos 
 * @param width 
 * @param height 
 * @param color 
 */
void SystemSDL::drawFillRect(Point2D pos, int width, int height, fs_eng::FSColor color) {
    SDL_FRect outlineRect = { static_cast<float>(pos.x), static_cast<float>(pos.y),
                              static_cast<float>(width), static_cast<float>(height)};
    setDrawColor(color);
    SDL_RenderFillRect( pRenderer_, &outlineRect );
}

/*!
 * This method uses the SDL_Image library to load a file called
 * cursors/cursors.png under the root path.
 * The file is loaded into the cursor surface.
 * \return False if the loading has failed. If it's the case,
 * pCursorSurface_ will be NULL.
 */
bool SystemSDL::loadCursorSprites() {
    LOG(Log::k_FLG_GFX, "SystemSDL", "loadCursorSprites", ("loading cursor sprites from file cursors/cursors.png"))
    cursor_rect_.w = cursor_rect_.h = kCursorWidth;

    SDL_Surface* pLoadedSurface = IMG_Load(fs_utl::File::getFreesyndDataFullPath("cursors/cursors.png").c_str());

    if (!pLoadedSurface) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "loadCursorSprites", ("Cannot load cursors image : %s", SDL_GetError()))
        return false;
    }

    pCursorTexture_ = SDL_CreateTextureFromSurface( pRenderer_, pLoadedSurface );

    //Get rid of old loaded surface
    SDL_DestroySurface( pLoadedSurface );

    if( pCursorTexture_ == nullptr ) {
        FSERR(Log::k_FLG_GFX, "SystemSDL", "loadCursorSprites", ("Cannot create cursor texture : %s", SDL_GetError()))
        return false;
    }
    SDL_SetTextureScaleMode(pCursorTexture_, SDL_SCALEMODE_NEAREST);

    return true;
}

/*!
 * Returns the mouse pointer coordinates using SDL_GetMouseState.
 * \param point The mouse coordinate.
 * \return See SDL_GetMouseState.
 */
uint32_t SystemSDL::getMousePos(Point2D &point) {
    float x, y;
    uint32_t buttons = SDL_GetMouseState(&x, &y);
    point = windowToGame(static_cast<int>(x), static_cast<int>(y));
    return buttons;
}

void SystemSDL::hideCursor() {
    if (pCursorTexture_!= NULL) {
        cursor_visible_ = false;
    } else {
        // Custom cursor surface doesn't
        // exists so use the default SDL Cursor
        SDL_HideCursor();
    }
}

void SystemSDL::showCursor() {
    if (pCursorTexture_ != NULL) {
        cursor_visible_ = true;
    } else {
        // Custom cursor surface doesn't
        // exists so use the default SDL Cursor
        SDL_ShowCursor();
    }
}

void SystemSDL::warpMouseToCenter() {
    int cx = viewportRect_.x + viewportRect_.w / 2;
    int cy = viewportRect_.y + viewportRect_.h / 2;
    SDL_WarpMouseInWindow(pWindow_, static_cast<float>(cx), static_cast<float>(cy));
    // Discard the synthetic SDL_EVENT_MOUSE_MOTION event that the warp generates
    // so it doesn't corrupt the panning delta on the next frame.
    SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_MOTION);
}

void SystemSDL::setRelativeMouseMode(bool enabled) {
    // SDL3 made the relative mouse mode a per window property
    SDL_SetWindowRelativeMouseMode(pWindow_, enabled);
}

void SystemSDL::getLastMouseRelDelta(float &xrel, float &yrel) const {
    xrel = lastRelX_;
    yrel = lastRelY_;
}

void SystemSDL::warpMouseTo(int gameX, int gameY) {
    if (viewportRect_.w == 0 || viewportRect_.h == 0) return;
    int wx = gameX * viewportRect_.w / gameWidth_  + viewportRect_.x;
    int wy = gameY * viewportRect_.h / gameHeight_ + viewportRect_.y;
    SDL_WarpMouseInWindow(pWindow_, static_cast<float>(wx), static_cast<float>(wy));
    SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_MOTION);
}

void SystemSDL::useMenuCursor() {
    update_cursor_ = true;
    cursor_rect_.x = cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::usePointerCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 24;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::usePointerYellowCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 24;
    cursor_rect_.y = 24;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::useTargetCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 48;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 10;
}

void SystemSDL::useTargetRedCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 72;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 10;
}

void SystemSDL::usePickupCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 0;
    cursor_rect_.y = 24;
    cursor_hs_x_ = cursor_hs_y_ = 2;
}

/*!
 * Returns true if the given key is currently held down.
 * Uses SDL_GetKeyboardState for polling (not event-based), so it works
 * correctly for keys held across multiple frames (e.g. WASD panning).
 */
bool SystemSDL::isKeyDown(fs_eng::FS_KeyCode key) const {
    const bool *state = SDL_GetKeyboardState(nullptr);
    if (key >= fs_eng::kKeyCode_A && key <= fs_eng::kKeyCode_Z) {
        int letter = key - fs_eng::kKeyCode_A;  // 0 = 'a', 25 = 'z'
        return state[SDL_SCANCODE_A + letter];
    }
    switch (key) {
        case fs_eng::kKeyCode_Up:    return state[SDL_SCANCODE_UP];
        case fs_eng::kKeyCode_Down:  return state[SDL_SCANCODE_DOWN];
        case fs_eng::kKeyCode_Left:  return state[SDL_SCANCODE_LEFT];
        case fs_eng::kKeyCode_Right: return state[SDL_SCANCODE_RIGHT];
        default: break;
    }
    return false;
}

/*!
 * Calls SDL_StartTextInput() will tell SDL3 to send SDL_EVENT_TEXT_INPUT events.
 * This method is called when a textfield widget receives focus.
 */
void SystemSDL::startReceiveText() {
    SDL_StartTextInput(pWindow_);
}

/*!
 * Calls SDL_StopTextInput() will tell SDL3 to stop sending SDL_EVENT_TEXT_INPUT events.
 * This method is called when a textfield widget loses focus.
 */
void SystemSDL::stopReceiveText() {
    SDL_StopTextInput(pWindow_);
}

std::unique_ptr<FSTexture> SystemSDL::createTexture() {
    return std::make_unique<FSTextureSDL>(pRenderer_);
}

/*!
 * Call SDL_GetPreferredLocales() to get the locales for the system.
 * If there is an error, return English silently.
 * @return If no language matches the system locales, return English
 */
fs_eng::FS_Lang SystemSDL::getLanguageFromSystem() {
    fs_eng::FS_Lang resLang = fs_eng::ENGLISH;
    SDL_Locale **locales = SDL_GetPreferredLocales(nullptr);
    if (locales != nullptr) {
        for (SDL_Locale **it = locales; *it != nullptr; it++) {
            const std::string lang((*it)->language);
            if (lang.compare("en") == 0) {
                resLang = fs_eng::ENGLISH;
                break;
            } else if (lang.compare("fr") == 0) {
                resLang = fs_eng::FRENCH;
                break;
            } else if (lang.compare("it") == 0) {
                resLang = fs_eng::ITALIAN;
                break;
            } else if (lang.compare("de") == 0) {
                resLang = fs_eng::GERMAN;
                break;
            }
        }
        SDL_free(locales);
    }

    return resLang;
}

}
