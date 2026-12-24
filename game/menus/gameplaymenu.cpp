/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2007  Davor Ocelic <docelic@mail.inet.hr>
 *   Copyright (C) 2010, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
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

#include "gameplaymenu.h"

#include <cassert>
#include <cmath>
#include <sstream>

#include "tracy/Tracy.hpp"

#include "fs-engine/gfx/animationmanager.h"
#include "fs-engine/sound/musicmanager.h"
#include "fs-engine/sound/soundmanager.h"
#include "menus/gamemenuid.h"
#include "fs-engine/menus/fliplayer.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/mgr/missionmanager.h"
#include "fs-kernel/model/shot.h"
#include "core/gamecontroller.h"
#include "core/gamesession.h"

#ifdef _WIN32
#include <windows.h>
#endif

// The number of pixel of a scroll
const int kScrollStep = 16;

const Point2D GameplayMenu::kMiniMapScreenPos = {0, 46 + 44 + 10 + 46 + 44 + 15 + 2 * 32 + 2};
const uint32_t GameplayMenu::kDoublePressMs = 400;
const uint32_t GameplayMenu::kPanicModeWindowMs = 80;

GameplayMenu::GameplayMenu(fs_eng::MenuManager *m) :
Menu(m, fs_game_menus::kMenuIdGameplay, fs_game_menus::kMenuIdDebrief),
tick_count_(0), last_animate_tick_(0),
drawHintYellowRect_(false),
hintTimer_(1200, false), hintColorTimer_(200, false), hintSpaceTimer_(500, false),
mission_(nullptr), selection_(), target_(nullptr),
mm_renderer_(kMiniMapScreenPos), warningTimer_(20000)
{
    cursorOnShow_ = kGameplayCursor;
    scroll_ = {0, 0};
    pan_accum_x_ = 0.0f;
    pan_accum_y_ = 0.0f;
    pan_vel_x_ = 0.0f;
    pan_vel_y_ = 0.0f;
    isPanning_ = false;
    tabHeld_ = false;
    last_motion_x_ = 0;
    last_motion_y_ = 0;
    ipa_chng_.ipa_chng = -1;
    pendingMapClick_.active = false;
    canPlayPoliceWarnSound_ = true;
    lastSelectionTick_ = 0;
}

/*!
 * Initialize the screen position centered on the squad leader.
 */
void GameplayMenu::initRenderers() {
    // Init renderers
    map_renderer_.init(mission_, &selection_);
    mm_renderer_.init(mission_, mission_->getSquad()->hasScanner(), missionPalette_);
    centerMinimapOnLeader();
}

/*!
 * Called before the menu is first shown.
 * Place to do some initializing.
 */
bool GameplayMenu::handleBeforeShow() {
    // Gameplay uses the native window aspect ratio so the view shows more of the map:
    // the game texture is resized to the window divided by the integer scale factor.
    g_System.setNativeAspectRatio(true);

    mission_ = g_missionCtrl.mission();
    mission_->start(g_gameCtrl.weaponManager());
    // init selection to the first selectable agent
    selection_.setSquad(mission_->getSquad());

    // init menu internal state
    isButtonSelectAllPressed_ = false;

    // set graphic palette
    missionPalette_ = mission_->map()->getTileManager()->getPalette();
    g_SpriteMgr.setPalette(missionPalette_);

    highlightLeaderMarker();
    updateMarkersPosition();

    initRenderers();

    isPlayerShooting_ = false;
    isPanning_ = false;
    tabHeld_ = false;

    // Register event handlers
    handleAgentDied_ = EventManager::listen<fs_knl::AgentDiedEvent>(this, &GameplayMenu::onAgentDiedEvent);
    handleWeaponSelected_ = EventManager::listen<fs_knl::ShootingWeaponSelectedEvent>(this, &GameplayMenu::onShootingWeaponSelectedEvent);
    handleAgentWarned_ = EventManager::listen<fs_knl::PoliceWarningEmittedEvent>(this, &GameplayMenu::onPoliceWarningEmittedEvent);
    handleMissionEnded_ = EventManager::listen<fs_knl::MissionEndedEvent>(this, &GameplayMenu::onMissionEndedEvent);

    // play game track
    g_MusicMgr.playSong(fs_eng::MusicManager::kMusicSongAssassinate, true);
    
    menu_manager_->resetSinceMouseDown();

    return true;
}

int GameplayMenu::isMousePositionScrollonX(Point2D point) {
    if (point.x < 5) {
        return -1;
    } else if (point.x > g_System.getGameWidth() - 5) {
        return 1;
    }

    return 0;
}

int GameplayMenu::isMousePositionScrollonY(Point2D point) {
    if (point.y < 5) {
        return -1;
    } else if (point.y > g_System.getGameHeight() - 5) {
        return 1;
    }

    return 0;
}

/*!
 * @brief 
 * @param point 
 */
void GameplayMenu::updateCursorFromTarget(const Point2D &point) {
    bool inrange = false;
    target_ = nullptr;

    if (point.x > 128) {
        for (size_t i = mission_->getSquad()->size(); mission_ && i < mission_->numPeds(); ++i) {
            fs_knl::PedInstance *p = mission_->ped(i);
            if (p->isAlive() && p->isDrawable()) {
                Point2D topLeftPt = { 10,
                    (1 + p->tileZ()) * fs_eng::Tile::kTileHeight/3 - 
                    (p->offZ() * fs_eng::Tile::kTileHeight/3) / 128};

                if (map_renderer_.isMouseHovering(point, *p, topLeftPt, {21, 34})) {
                    // mouse pointer is on the object, so it's the new target
                    target_ = p;
                    inrange = selection_.isTargetInRange(mission_, target_);
                    break;
                }
            }
        }

        if (target_ == nullptr) {
            for (size_t i = 0; mission_ && i < mission_->numVehicles(); ++i) {
                fs_knl::Vehicle *v = mission_->vehicle(i);
                // TrainHead cannot be selected to prevent player from putting agents in it
                if (v->isAlive() && v->getType() != fs_knl::Vehicle::kVehicleTypeTrainHead) {
                    Point2D topLeftPt = { 20, 10 + v->tileZ() * fs_eng::Tile::kTileHeight/3};
                
                    if (map_renderer_.isMouseHovering(point, *v, topLeftPt, {40, 32})) {
                        target_ = v;
                        inrange = selection_.isTargetInRange(mission_, target_);
                        break;
                    }
                }
            }
        }

        if (target_ == nullptr) {
            for (size_t i = 0; mission_ && i < mission_->numWeaponsOnGround(); ++i) {
                fs_knl::WeaponInstance *w = mission_->weaponOnGround(i);

                if (w->isDrawable()) {
                    Point2D topLeftPt = { 10, -4 + w->tileZ() * fs_eng::Tile::kTileHeight/3
                            + (w->offZ() * fs_eng::Tile::kTileHeight/3) / 128};
                
                    if (map_renderer_.isMouseHovering(point, *w, topLeftPt, {20, 15})) {
                        target_ = w;
                        break;
                    }
                }
            }
        }
    }

    if (target_) {
        if (target_->is(fs_knl::MapObject::kNaturePed) ||
            target_->is(fs_knl::MapObject::kNatureVehicle)) {
            if (inrange)
                g_System.useTargetRedCursor();
            else
                g_System.useTargetCursor();
        } else if (target_->is(fs_knl::MapObject::kNatureWeapon)) {
            g_System.usePickupCursor();
        }
    } else if (point.x > 128) {
            g_System.usePointerCursor();
    } else {
            g_System.usePointerYellowCursor();
    }
}

bool GameplayMenu::handleTick(uint32_t elapsed)
{
    ZoneScoped;
    if (paused_)
        return true;

    tick_count_ += elapsed;

    if (mission_->isRunning()) {
        // Update stats
        mission_->stats()->incrMissionDuration(elapsed);
        mission_->checkObjectives();
    }

    if (!canPlayPoliceWarnSound_ && warningTimer_.update(elapsed)) {
        // wait an amount of time before allowing another warning
        canPlayPoliceWarnSound_ = true;
    }

    Point2D mousePos;
    g_System.getMousePos(mousePos);

    // Scroll the map
    if (scroll_.x != 0) {
        map_renderer_.scrollOnX(scroll_.x);
        scroll_.x = isMousePositionScrollonX(mousePos) * kScrollStep;
    }

    if (scroll_.y != 0) {
        map_renderer_.scrollOnY(scroll_.y);
        scroll_.y = isMousePositionScrollonY(mousePos) * kScrollStep;
    }

    // WASD smooth panning: velocity exponentially eases toward the target speed
    // for smooth acceleration and deceleration.
    static constexpr float kWASDPanMaxSpeed = 1.0f;  // pixels per millisecond
    static constexpr float kWASDPanSmooth  = 0.02f;  // smoothing rate per ms (tau ~50ms)
    {
        float dx = 0.f, dy = 0.f;
        if (g_System.isKeyDown(fs_eng::kKeyCode_A)) dx -= 1.f;
        if (g_System.isKeyDown(fs_eng::kKeyCode_D)) dx += 1.f;
        if (g_System.isKeyDown(fs_eng::kKeyCode_W)) dy -= 1.f;
        if (g_System.isKeyDown(fs_eng::kKeyCode_S)) dy += 1.f;

        float targetVx = dx * kWASDPanMaxSpeed;
        float targetVy = dy * kWASDPanMaxSpeed;

        // Exponential lerp: vel approaches target smoothly regardless of frame rate
        float alpha = 1.f - std::exp(-kWASDPanSmooth * elapsed);
        pan_vel_x_ += alpha * (targetVx - pan_vel_x_);
        pan_vel_y_ += alpha * (targetVy - pan_vel_y_);

        if (std::fabs(pan_vel_x_) > 0.001f || std::fabs(pan_vel_y_) > 0.001f) {
            pan_accum_x_ += pan_vel_x_ * elapsed;
            pan_accum_y_ += pan_vel_y_ * elapsed;
            int ipx = static_cast<int>(pan_accum_x_);
            int ipy = static_cast<int>(pan_accum_y_);
            if (ipx != 0) { pan_accum_x_ -= ipx; }
            if (ipy != 0) { pan_accum_y_ -= ipy; }
            if (ipx != 0 || ipy != 0) {
                if (!map_renderer_.panBy(ipx, ipy)) {
                    pan_vel_x_ = 0.f;
                    pan_vel_y_ = 0.f;
                }
            }
        }
    }

    if (tick_count_ - last_animate_tick_ > 33) {
        uint32_t diff = tick_count_ - last_animate_tick_;
        last_animate_tick_ = tick_count_;

        mission_->handleTick(elapsed, diff);

        updateMarkersPosition();
    }

    if (pendingMapClick_.active) {
        pendingMapClick_.elapsed += elapsed;
        if (pendingMapClick_.elapsed >= kPanicModeWindowMs) {
            flushPendingMapClick();
        }
    }

    mm_renderer_.handleTick(elapsed);

    updateIPALevelMeters(elapsed);

    // If scrolling has happen, then update cursor
    updateCursorFromTarget(mousePos);

    updateMissionHint(elapsed);

    return true;
}

void GameplayMenu::handleRender() {
    map_renderer_.render();
    // Only fill the column black where UI elements actually live.
    // Below the minimap the map is visible through the panel column.
    const int kPanelHeight = kMiniMapScreenPos.y + MinimapRenderer::kMiniMapSizePx;
    g_System.drawFillRect({0,0}, MapRenderer::kGameplayPanelWidth, kPanelHeight, menu_manager_->kMenuColorBlack);
    agt_sel_renderer_.render(selection_, mission_->getSquad(), missionPalette_);
    drawSelectAllButton();
    drawMissionHint();
    drawWeaponSelectors();
    mm_renderer_.render(missionPalette_);

    if (paused_) {
        drawPausePanel();
    }

#ifdef _DEBUG
    // drawing of different sprites
//    g_SpriteMgr.sprite(9 * 40 + 1)->draw(0, 0, 0, false, true);
#if 0
    // 1601 == start of weapons icons for sidebar
    // 1621 == start of selected weapons icons for sidebar
    // 1748 == start of agent selectors for sidebar
    // 1772 == start of selected agent selectors for sidebar
    g_Screen.clear(1);
    int x = 0, y = 0, my = 0;
    for (int i = 1756; i < g_SpriteMgr.spriteCount(); i++) {
        Sprite *s = g_SpriteMgr.sprite(i);

        if (y + s->height() > GAME_SCREEN_HEIGHT) {
            printf("last sprite %i\n", i - 1);
            break;
        }

        if (x + s->width() > GAME_SCREEN_WIDTH) {
            x = 0;
            y += my;
            my = 0;
        }

        s->draw(x, y, 0);
        x += s->width();
        if (s->height() > my)
            my = s->height();
    }
#endif
    // this is used in combination with keys

#endif
#ifdef FS_TRACK_FPS
    std::stringstream fpsText;
    static uint32_t current_time = 0;
    static uint32_t last_time = 0;
    static float fps = 0;
    static int frame = 0;

    current_time = g_System.getTicks();

    uint32_t elapsed = current_time - last_time;
    frame++;

    if (elapsed > 1000) {
        fps = (float) frame / ((float) elapsed / 1000.0f);
        frame = 0;
        last_time = current_time;
    }

    fpsText << "FPS: " << fps;
    gameFont()->drawText(10, g_System.getGameHeight() - 15, fpsText.str().c_str(), menu_manager_->kMenuColorYellow);
#endif
}

void GameplayMenu::handleLeave()
{
    g_System.setNativeAspectRatio(false);
    if (isPanning_) {
        isPanning_ = false;
        g_System.setRelativeMouseMode(false);
        g_System.showCursor();
        // Don't restore position on leave — the menu is going away anyway
    }
    g_MusicMgr.stopCurrentSong();

    // Remove handlers to prevent events coming after the end of mission
    EventManager::remove_listener(handleAgentDied_);
    EventManager::remove_listener(handleWeaponSelected_);
    EventManager::remove_listener(handleAgentWarned_);
    EventManager::remove_listener(handleMissionEnded_);

    selection_.clear();

    tick_count_ = 0;
    last_animate_tick_ = 0;
    target_ = NULL;
    mission_ = NULL;
    scroll_ = {0, 0};
    pan_accum_x_ = 0.0f;
    pan_accum_y_ = 0.0f;
    pan_vel_x_ = 0.0f;
    pan_vel_y_ = 0.0f;
    isPanning_ = false;
    tabHeld_ = false;
    paused_ = false;
    ipa_chng_.ipa_chng = -1;
    pendingMapClick_.active = false;
}

void GameplayMenu::handleMouseMotion(Point2D point, [[maybe_unused]] uint32_t state) {
    // Panning with Tab + mouse or middle-mouse drag
    bool middleHeld = (state & kMouseMiddleButtonMask) != 0;
    bool shouldPan = tabHeld_ || middleHeld;

    if (shouldPan && !isPanning_) {
        panStartPos_ = {last_motion_x_, last_motion_y_};
        isPanning_ = true;
        pan_accum_x_ = 0.0f;
        pan_accum_y_ = 0.0f;
        g_System.hideCursor();
        // Relative mouse mode locks the OS cursor in place and delivers raw
        // deltas, bypassing screen-edge clamping and macOS Dock friction that
        // made downward panning feel sluggish.
        g_System.setRelativeMouseMode(true);
        last_motion_x_ = g_System.getGameWidth() / 2;
        last_motion_y_ = g_System.getGameHeight() / 2;
        // Skip this event: point is still an absolute position while
        // last_motion was just set to centre, so the delta would be garbage.
        return;
    } else if (!shouldPan && isPanning_) {
        stopPanning();
    }

    if (isPanning_) {
        // Use the untruncated float delta from the system and accumulate
        // sub-pixel remainders — same technique as WASD panning — to avoid
        // the jitter caused by truncating fractional game-pixel deltas at
        // higher display scales (e.g. 2× window → scale 0.5 → every other
        // raw mouse pixel was silently dropped).
        constexpr float kMousePanSpeed = 3.0f;
        float rawX, rawY;
        g_System.getLastMouseRelDelta(rawX, rawY);
        pan_accum_x_ += rawX * kMousePanSpeed;
        pan_accum_y_ += rawY * kMousePanSpeed;

        int ipx = static_cast<int>(pan_accum_x_);
        int ipy = static_cast<int>(pan_accum_y_);
        pan_accum_x_ -= ipx;
        pan_accum_y_ -= ipy;

        if (ipx != 0 || ipy != 0) {
            map_renderer_.panBy(ipx, ipy);
        }

        // Reset to centre so the next event's delta is computed correctly
        // (the system reports position as centre + raw delta in relative mode).
        last_motion_x_ = g_System.getGameWidth() / 2;
        last_motion_y_ = g_System.getGameHeight() / 2;
        return;
    }

    last_motion_x_ = point.x;
    last_motion_y_ = point.y;

    // locking mouse motion on ipa change until mouseup is recieved
    if (ipa_chng_.ipa_chng != -1 && menu_manager_->isMouseDragged()) {
        fs_knl::PedInstance *p = mission_->ped(ipa_chng_.agent_used);
        if (p->isAlive()) {
            uint8_t percent = agt_sel_renderer_.getPercentageAnyX(
                ipa_chng_.agent_used, point.x);

            applyIPAFromBar(ipa_chng_.agent_used,
                static_cast<IPAStim::IPAType>(ipa_chng_.ipa_chng), percent);
            return;
        } else
            ipa_chng_.ipa_chng = -1;
    }

    scroll_.x = isMousePositionScrollonX(point) * kScrollStep;
    scroll_.y = isMousePositionScrollonY(point) * kScrollStep;

    updateCursorFromTarget(point);

    if (point.x < 129 && isPlayerShooting_) {
        stopShootingEvent();
    }

    if (isPlayerShooting_) {
        // update direction for each shooting player
        fs_knl::TilePoint mapPt = map_renderer_.getTilePointFromMouse(point);
        if (getAimedAt(mapPt, target_)) {
            fs_knl::WorldPoint aimedAtLocW(mapPt);
            for (SquadSelection::Iterator it = selection_.begin(); it != selection_.end(); ++it) {
                fs_knl::PedInstance *pAgent = *it;
                if (pAgent->isUsingWeapon()) {
                    // If ped is currently shooting
                    // then update the action with new shooting target
                    pAgent->updateShootingTarget(aimedAtLocW);
                }
            }
        }
    }
}

bool GameplayMenu::handleMouseDown(Point2D point, int button)
{
    if (paused_)
        return true;

    if (point.x < 129) {
        // Is control button pressed
        bool ctrl = g_System.isKeyModStatePressed(fs_eng::KMD_CTRL);

        // First check if player has clicked on agent selectors
        SelectorEvent selEvt;
        if (agt_sel_renderer_.hasClickedOnAgentSelector(point.x, point.y, selEvt)) {
            switch (selEvt.eventType) {
            case SelectorEvent::kSelectAgent:
                // Handle agent selection. Click on an agent changes selection
                // to it. If control key is pressed, add or removes agent from
                // current selection.
                selectAgent(selEvt.agentSlot, ctrl);
                break;
            case SelectorEvent::kSelectIpa:
                ipa_chng_.ipa_chng = selEvt.IpaType;
                ipa_chng_.agent_used = selEvt.agentSlot;
                applyIPAFromBar(selEvt.agentSlot, selEvt.IpaType, selEvt.percentage);
                break;
            case SelectorEvent::kNone:
                break;
            }
        } else if (point.y >= 42 + 48 && point.y < 42 + 48 + 10) {
            // User clicked on the select all button
            selectAllAgents();
        }
        else if (point.y >= 2 + 46 + 44 + 10 + 46 + 44 + 15
                 && point.y < 2 + 46 + 44 + 10 + 46 + 44 + 15 + 64)
        {
            // user clicked on the weapon selector
            handleClickOnWeaponSelector(point, button);
        } else if ( point.y > kMiniMapScreenPos.y && button == kMouseLeftButton) {
            handleClickOnMinimap(point);
        }
    } else {
        // User clicked on the map
        handleMouseDownOnMap(point, button);
    }

    return true;
}

/*!
 * The user has clicked on the weapon selector.
 * \param point Mouse coord
 * \param button Mouse button that was clicked
 */
void GameplayMenu::handleClickOnWeaponSelector(Point2D point, int button) {
    uint8_t w_num = static_cast<uint8_t>(((point.y - (2 + 46 + 44 + 10 + 46 + 44 + 15)) / 32) * 4
            + point.x / 32);
    fs_knl::PedInstance *pLeader = selection_.leader();
    if (pLeader->isAlive()) {
        bool is_ctrl = g_System.isKeyModStatePressed(fs_eng::KMD_CTRL);
        if (w_num < pLeader->numWeapons()) {
            if (button == kMouseLeftButton) {
                // Button 1 : selection/deselection of weapon for all selection
                handleWeaponSelection(w_num, is_ctrl);
            } else {
                // Button 3 : drop weapon from selected agent inventory
                pLeader->addActionPutdown(w_num, is_ctrl);
            }
        }
    }
}

void GameplayMenu::setIPAForAgent(size_t slot, IPAStim::IPAType ipa_type, uint8_t percentage) {
    fs_knl::PedInstance *ped = mission_->ped(slot);
    if (ped->isDead())
        return;

    ped->setIPAAmount(ipa_type, percentage);
}

/*!
 * @brief Applies the amount chosen on an agent's IPA bar. If the agent is
 * selected, every selected agent gets the amount, otherwise only that agent.
 * Dead agents are ignored.
 * @param slot The slot of the agent whose bar was used
 * @param ipa_type The IPA level to change
 * @param percentage The new amount
 */
void GameplayMenu::applyIPAFromBar(size_t slot, IPAStim::IPAType ipa_type, uint8_t percentage) {
    if (selection_.isAgentSelected(slot)) {
        for (size_t i = 0; i < fs_knl::Squad::kMaxSlot; ++i) {
            if (selection_.isAgentSelected(i)) {
                setIPAForAgent(i, ipa_type, percentage);
            }
        }
    } else {
        setIPAForAgent(slot, ipa_type, percentage);
    }
}

void GameplayMenu::updateIPALevelMeters(uint32_t elapsed) {
    for (auto it = mission_->getSquad()->alive_begin(); it != mission_->getSquad()->alive_end(); ++it) {
        (*it)->updateAllIPA(elapsed);
    }
}

/*!
 * React to a click on the map
 * @param mapPt Where the player clicked on the map
 * @param pTarget The object under the cursor when he clicked (may be null)
 * @param button The mouse button he clicked
 * @param ctrl True if control key was pressed when he clicked
 */
void GameplayMenu::handleClickOnMap(fs_knl::TilePoint mapPt, fs_knl::ShootableMapObject *pTarget,
        int button, bool ctrl) {

#ifdef _DEBUG
    if (g_System.isKeyModStatePressed(fs_eng::KMD_ALT)) {
        printf("Tile x:%d, y:%d, z:%d, ox:%d, oy:%d\n",
            mapPt.tx, mapPt.ty, mapPt.tz, mapPt.ox, mapPt.oy);

        if (pTarget) {
            printf("   > target(%i) : %s\n",
                pTarget->id(), pTarget->natureName());
            printf("   >   Tile : %d, %d, %d\n", pTarget->tileX(), pTarget->tileY(), pTarget->tileZ());
        }

        int tileid = mission_->map()->getTileIdAt(mapPt.tx, mapPt.ty, mapPt.tz);
        printf("Tile id %d\n", tileid);
        return;
    }
#endif //_DEBUG

    if (button == kMouseLeftButton) {
        if (pTarget) {
            switch (pTarget->nature()) {
            case fs_knl::MapObject::kNatureWeapon:
                selection_.pickupWeapon(dynamic_cast<fs_knl::WeaponInstance *>(pTarget), ctrl);
                break;
            case fs_knl::MapObject::kNaturePed:
                selection_.followPed(dynamic_cast<fs_knl::PedInstance *>(pTarget));
                break;
            case fs_knl::MapObject::kNatureVehicle:
                selection_.enterOrLeaveVehicle(dynamic_cast<fs_knl::Vehicle *>(pTarget), ctrl);
                break;
            default:
                break;
            }
        } else if (mission_->findReachableTileFromBase(mapPt)) {
            selection_.moveTo(mapPt, ctrl);
        }
    } else if (button == kMouseRightButton) {
        if (getAimedAt(mapPt, pTarget)) {
            isPlayerShooting_ = true;
            fs_knl::WorldPoint aimedAtLocW(mapPt);
            selection_.shootAt(aimedAtLocW);
        }
    }
}

/*!
 * A mouse button was pressed on the map. The click is not executed at once:
 * if the other button among left and right is pressed within kPanicModeWindowMs,
 * Panic Mode is triggered instead and neither click is executed.
 * @param point Where the player clicked in screen coordinates
 * @param button The mouse button he pressed
 */
void GameplayMenu::handleMouseDownOnMap(Point2D point, int button) {
    if (button != kMouseLeftButton && button != kMouseRightButton) {
        return;
    }

    if (pendingMapClick_.active) {
        if (pendingMapClick_.button != button) {
            // The other button was pressed within kPanicModeWindowMs: Panic Mode
            pendingMapClick_.active = false;
            selection_.triggerPanicMode();
            return;
        }
        flushPendingMapClick();
    }

    // Keep what the player clicked on, as the map may scroll and
    // the cursor move before the click is executed
    pendingMapClick_.active = true;
    pendingMapClick_.mapPt = map_renderer_.getTilePointFromMouse(point);
    pendingMapClick_.pTarget = target_;
    pendingMapClick_.button = button;
    pendingMapClick_.ctrl = g_System.isKeyModStatePressed(fs_eng::KMD_CTRL);
    pendingMapClick_.elapsed = 0;
}

/*!
 * Executes the map click that was held back waiting for a possible Panic Mode.
 */
void GameplayMenu::flushPendingMapClick() {
    if (pendingMapClick_.active) {
        pendingMapClick_.active = false;
        handleClickOnMap(pendingMapClick_.mapPt, pendingMapClick_.pTarget,
            pendingMapClick_.button, pendingMapClick_.ctrl);
    }
}

/*!
 * User has clicked on the minimap. All selected agent go to destination.
 * Clicking on the minimap does not allow to shoot or to use objects.
 * \param point minimap coordinate
 */
void GameplayMenu::handleClickOnMinimap(Point2D point) {
    // convert minimap coordinate in map coordinate
    fs_knl::TilePoint pt = mm_renderer_.minimapToMapPoint(point.add(-kMiniMapScreenPos.x, -kMiniMapScreenPos.y));
    // As minimap is flat, we can't see the height. So take the Z coordinate
    // of the leader as a reference
    pt.tz = selection_.leader()->tileZ();
    if (mission_->getWalkableClosestByZ(pt))
    {
        // Destination is walkable so go
        selection_.moveTo(pt, false);
     }
}

/*!
 * Set the point on the map the player is aiming at.
 * It depends on whether the player has clicked on a shootable target
 * or a point on the ground.
 * @param basePt base tilepoint corresponding to the click on the map.
 *  basePt will be updated with the final position.
 * @param pTarget The object the player is aiming at (may be null)
 * @return True if location has been set.
 */
bool GameplayMenu::getAimedAt(fs_knl::TilePoint &basePt, fs_knl::ShootableMapObject *pTarget) {
    bool locationSet = false;

    if (pTarget) {
        //  Player has aimed an object
        basePt = pTarget->position();
        // z is set to half the size of the object
        // TODO : check that the line below is correct as size may not be expressed as Tilepoint coords
        basePt.oz += pTarget->sizeZ() >> 1;
        locationSet = true;
    } else {
        // Player is shooting on the ground
        if (mission_->findShootableTileFromBase(basePt)) {
            locationSet = true;
        }
    }

    return locationSet;
}

/*!
 *
 */
void GameplayMenu::stopShootingEvent()
{
    isPlayerShooting_ = false;
    for (SquadSelection::Iterator it = selection_.begin(); it != selection_.end(); ++it) {
        fs_knl::PedInstance *pAgent = *it;

        pAgent->stopShooting();
    }
}


void GameplayMenu::handleMouseUp([[maybe_unused]] Point2D point, int button)
{
    ipa_chng_.ipa_chng = -1;

    if (button == kMouseMiddleButton) {
        if (isPanning_ && !tabHeld_) {
            stopPanning();
        }
        return;
    }

    // A short click is released before the Panic Mode window ends
    if (pendingMapClick_.active && pendingMapClick_.button == button) {
        flushPendingMapClick();
    }

    if (button == kMouseRightButton && isPlayerShooting_) {
        stopShootingEvent();
    }

}

/*!
 * Stops the panning in progress: leaves relative mouse mode, shows the cursor
 * again and puts it back where the panning started.
 */
void GameplayMenu::stopPanning() {
    isPanning_ = false;
    pan_accum_x_ = 0.0f;
    pan_accum_y_ = 0.0f;
    pan_vel_x_ = 0.0f;
    pan_vel_y_ = 0.0f;
    g_System.setRelativeMouseMode(false);
    g_System.showCursor();
    g_System.warpMouseTo(panStartPos_.x, panStartPos_.y);
}

void GameplayMenu::handleKeyUp(const fs_eng::FS_Key key) {
    if (key.keyCode == fs_eng::kKeyCode_Tab) {
        tabHeld_ = false;
        if (isPanning_) {
            stopPanning();
        }
    }
}

bool GameplayMenu::handleUnMappedKey(const fs_eng::FS_Key key) {
    bool consumed = true;

    // Pause/unpause game
    if (key.keyCode == fs_eng::kKeyCode_P) {
        paused_ = !paused_;
        if (paused_) {
            pendingMapClick_.active = false;
            stopShootingEvent();
            g_MusicMgr.pause();
        } else {
            g_MusicMgr.resume();
        }
        return true;
    }

    // Tab is held down to pan the map with the mouse
    if (key.keyCode == fs_eng::kKeyCode_Tab) {
        tabHeld_ = true;
        return true;
    }

    if (paused_)
        return true;

    bool ctrl = g_System.isKeyModStatePressed(fs_eng::KMD_CTRL);

    // SPACE is pressed when the mission failed or succeeded to return
    // to debrief menu
    if (key.keyCode == fs_eng::kKeyCode_Space) {
        if (mission_->completed() || mission_->failed()) {
            if (mission_->completed()) {
                // Display success animation
                menu_manager_->gotoMenu(fs_game_menus::kMenuIdFliSuccess);
            }
            else if (mission_->failed()) {
                menu_manager_->gotoMenu(fs_game_menus::kMenuIdFliFailedMission);
            }

            return true;
        }
    } else if (key.keyCode == fs_eng::kKeyCode_Escape) {
        if (mission_->isRunning()) {
            // Abort mission
            mission_->endWithStatus(fs_knl::Mission::kMissionStatusAborted);
        }
        // Display only the menu up animation
        menu_manager_->gotoMenu(fs_game_menus::kMenuIdFliMissionAborted);
        return true;
    }

    // Handle agent selection by numeric keys. Key 0 cycles between one agent
    // selection and all 4 agents.
    if (key.keyCode == fs_eng::kKeyCode_0) {
        // This code is exactly the same as for clicking on "group-button"
        // as you can see above.
        selectAllAgents();
    }
    // Individual keys select the specified agent unless ctrl is pressed -
    // then they add/remove agent from current selection.
    else if (key.keyCode >= fs_eng::kKeyCode_1 && key.keyCode <= fs_eng::kKeyCode_4) {
        size_t agentIdx = static_cast<size_t>(key.keyCode - fs_eng::kKeyCode_1);
        // Double press on the same key make the screen centers on the selection
        if ((tick_count_ - lastSelectionTick_) < kDoublePressMs) {
            if (selection_.getLeaderSlot() == agentIdx) {
                map_renderer_.centerMapOnPed(selection_.leader());
            }
        } else {
            lastSelectionTick_ = tick_count_;
        }
        
        if (selection_.getLeaderSlot() != agentIdx) {
            selectAgent(agentIdx, ctrl);
        }
        
    } else if (key.keyCode == fs_eng::kKeyCode_Left) { // Scroll the map to the left
        scroll_.x = -kScrollStep;
    } else if (key.keyCode == fs_eng::kKeyCode_Right) { // Scroll the map to the right
        scroll_.x = kScrollStep;
    } else if (key.keyCode == fs_eng::kKeyCode_Up) { // Scroll the map to the top
        scroll_.y = -kScrollStep;
    } else if (key.keyCode == fs_eng::kKeyCode_Down) { // Scroll the map to the bottom
        scroll_.y = kScrollStep;
    }

#ifdef _DEBUG
    else if (key.keyCode == fs_eng::kKeyCode_F11) {
        mission_->endWithStatus(fs_knl::Mission::kMissionStatusCompleted);
        return true;
    } else if (key.keyCode == fs_eng::kKeyCode_F12) {
        mission_->endWithStatus(fs_knl::Mission::kMissionStatusFailed);
        return true;
    }
#endif
    else if (key.keyCode >= fs_eng::kKeyCode_F1 && key.keyCode <= fs_eng::kKeyCode_F8) {
        // Those keys are direct access to inventory
        uint8_t weapon_idx = (uint8_t) key.keyCode - (uint8_t) fs_eng::kKeyCode_F1;
        handleWeaponSelection(weapon_idx, ctrl);
        return true;
    } else if ((key.keyCode == fs_eng::kKeyCode_D) && ctrl && mission_->isRunning()) { // selected agents are killed with 'd'
        // save current selection as it will be modified when agents die
        std::vector<fs_knl::PedInstance *> agents_suicide;
        for (SquadSelection::Iterator it = selection_.begin();
                        it != selection_.end(); ++it) {
                agents_suicide.push_back(*it);
        }

        for (size_t i=0; i < agents_suicide.size(); i++) {
            agents_suicide[i]->commitSuicide();
        }
    } else {
        consumed = false;
    }

#ifdef _DEBUG
#if 0
    static int sound_num = 20;
    if (key.unicode == 'i') {
     g_SoundMgr.play((snd::InGameSample)sound_num);
     printf("sn %i\n", sound_num);
     sound_num++;
     if (sound_num == 33)
         sound_num = 20;
    }
#endif

#if 0
    if (key == KEY_i)
        mission_->ped(0)->setTileY(mission_->ped(0)->tileY() - 1);

    if (key == KEY_k)
        mission_->ped(0)->setTileY(mission_->ped(0)->tileY() + 1);

    if (key == KEY_j)
        mission_->ped(0)->setTileX(mission_->ped(0)->tileX() - 1);

    if (key == KEY_l)
        mission_->ped(0)->setTileX(mission_->ped(0)->tileX() + 1);

    if (key == KEY_PAGEUP) {
        if (mission_->ped(0)->tileZ() < mission_->mmax_z_)
            mission_->ped(0)->setTileZ(mission_->ped(0)->tileZ() + 1);
    }

    if (key == KEY_PAGEDOWN) {
        if (mission_->ped(0)->tileZ() > 0)
            mission_->ped(0)->setTileZ(mission_->ped(0)->tileZ() - 1);
    }

    if (key == KEY_o) {
        mission_->ped(0)->setOffZ(mission_->ped(0)->offZ() + 8);
        if (mission_->ped(0)->tileZ() >= mission_->mmax_z_) {
            mission_->ped(0)->setTileZ(mission_->mmax_z_ - 1);
            mission_->ped(0)->setOffZ(127);
        }
    }

    if (key == KEY_p) {
        mission_->ped(0)->setOffZ(mission_->ped(0)->offZ() - 8);
        if (mission_->ped(0)->tileZ() < 0) {
            mission_->ped(0)->setTileZ(0);
            mission_->ped(0)->setOffZ(0);
        }
    }
    if (mission_->ped(0)->offZ() != 0)
        mission_->ped(0)->setVisZ(mission_->ped(0)->tileZ() - 1);
    else
        mission_->ped(0)->setVisZ(mission_->ped(0)->tileZ());

    printf("%i %i %i\n", mission_->ped(0)->tileX(), mission_->ped(0)->tileY(),
        mission_->ped(0)->tileZ());
#endif

#if 0
    // when directional pathfinding will be implemented this will be used
    // for tests
    if (key == KEY_t) {
        mission_->vehicle(0)->setDirection(
                mission_->vehicle(0)->direction() + 1);
    }

    if (key == KEY_y) {
        mission_->vehicle(0)->setDirection(
                mission_->vehicle(0)->direction() - 1);
    }
#endif

#endif //_DEBUG

    return consumed;
}

void GameplayMenu::drawSelectAllButton() {
    // 64x10
    if(isButtonSelectAllPressed_) {
        g_SpriteMgr.drawSprite(1792, {0, 46 + 44});
        g_SpriteMgr.drawSprite(1793, {64, 46 + 44});
    } else {
        g_SpriteMgr.drawSprite(1796, {0, 46 + 44});
        g_SpriteMgr.drawSprite(1797, {64, 46 + 44});
    }
}

/*!
 * Manage the animation of the hint display.
 * We either display the current action of the squad leader or
 * the mission's objective if mission is ongoing or a status
 * if mission has failed.
 * For objective/status, the font is blinking and there is 
 * a yellow box to accentuate the display
 * @param elapsed 
 */
void GameplayMenu::updateMissionHint(uint32_t elapsed) {
    drawHintYellowRect_ = false;
    hintTimer_.update(elapsed);

    if (hintTimer_.state()) {
        fs_knl::PedInstance *pLeader = selection_.leader();
        if (pLeader->hasDestination()) {
            hint_ = getMessage("HINT_GOING");
        } else {
            hint_ = getMessage("HINT_OBSERVING");
        }
        if (pLeader->isState(fs_knl::kPedActionStatePickUp)) {
            hint_ = getMessage("HINT_PICKUP_WEAPON");
        }
        if (pLeader->isHitByBullet()) {
            hint_ = getMessage("HINT_HIT_BY_BULLET");
        }
        hintColor_ = 14;
    } else {
        hintColorTimer_.update(elapsed);
        hintColor_ = hintColorTimer_.state() ? 0 : 11;

        if (mission_->isRunning()) {
            if (target_ && 
                    target_->nature() == fs_knl::MapObject::kNatureWeapon && 
                    target_->isDrawable()) {
                // The player is pointing to a weapon on ground -> display the name of weapon
                hint_ = static_cast<fs_knl::WeaponInstance *>(target_)->name();
                hintColor_ = hintColorTimer_.state() ? 14 : 11;
            } else {
                mission_->objectiveMsg(hint_);
                drawHintYellowRect_ = hintColorTimer_.state();
            }
        } else {
            hintSpaceTimer_.update(elapsed);
            if (hintSpaceTimer_.state()) { // When true, we display the press space message
                hint_ = getMessage("HINT_PRESS_SPACE");
            } else {
                if (mission_->failed()) {
                    hint_ = getMessage("HINT_MISSION_FAILED");
                } else {
                    hint_ = getMessage("HINT_MISSION_COMPLETE");
                }
            }
        }
    }
}

/*!
 * @brief 
 */
void GameplayMenu::drawMissionHint() {
    g_SpriteMgr.drawSprite(1798, {0, 46 + 44 + 10 + 46 + 44 - 1});
    g_SpriteMgr.drawSprite(1799, {64, 46 + 44 + 10 + 46 + 44 - 1});

    if (drawHintYellowRect_) {
        g_System.drawFillRect({0, 46 + 44 + 10 + 46 + 44}, 128, 12, menu_manager_->kMenuColorYellow);
    }

    int width = gameFont()->textWidth(hint_, false);
    int x = 64 - width / 2;
    fs_eng::FSColor aColor;
    menu_manager_->getColorFromMenuPalette(hintColor_, aColor);
    gameFont()->drawText(x, 46 + 44 + 10 + 46 + 44 + 2 - 1, hint_, aColor);
}

void GameplayMenu::drawPausePanel() {
    std::string str_paused = getMessage("GAME_PAUSED");
    fs_eng::MenuFont *font_used = getMenuFont(fs_eng::FontManager::SIZE_1);
    int txt_width = font_used->textWidth(str_paused);
    int txt_posx = g_System.getGameWidth() / 2 - txt_width / 2;
    int txt_height = font_used->textHeight(false);
    int txt_posy = g_System.getGameHeight() / 2 - txt_height / 2;

    g_System.drawFillRect({txt_posx - 10, txt_posy - 5},
        txt_width + 20, txt_height + 10, menu_manager_->kMenuColorBlack);
    fs_eng::FSColor aColor;
    menu_manager_->getColorFromMenuPalette(11, aColor);
    gameFont()->drawText(txt_posx, txt_posy, str_paused, aColor);
}

void GameplayMenu::drawWeaponSelectors() {
    fs_knl::PedInstance *p = NULL;

    p = selection_.leader();

    if (p) {
        bool draw_pw = true;
        for (uint8_t j = 0; j < 2; j++) {
            for (uint8_t i = 0; i < 4; i++) {
                fs_knl::WeaponInstance *wi = NULL;
                int s = 1601;
                // NOTE: weapon selectors can be drawn by drawFrame instead
                // of using current draw(), animations are folowing:
                // 285,286 empty selector :: 287 persuadatron 289
                // 291 pistol 293 :: 295 gauss gun 297 :: 299 shotgun 301
                // 303 uzi 305 :: 307 minigun 309 :: 311 laser gun 313
                // 315 flamer 317 :: 319 long range 321 :: 323 scanner 325
                // 327 medikit 329 :: 331 time bomb 333 :: 343 access card 345
                // 351 energy shield 353

                if (i + j * 4u < p->numWeapons()) {
                    wi = p->weapon(i + j * 4u);
                    s = wi->getClass()->selector();
                    if (p->selectedWeapon() && p->selectedWeapon() == wi)
                        s += 40;
                } else if (draw_pw) {
                    if (target_ && target_->nature() == fs_knl::MapObject::kNatureWeapon
                        && target_->isDrawable())
                    {
                        // player is pointing a weapon on the ground and there's space
                        // in the inventory to display its icon
                        wi = (fs_knl::WeaponInstance *)target_;
                        draw_pw = false;
                        s = wi->getClass()->selector() + 40;
                    }
                }

                g_SpriteMgr.drawSprite(s, {32 * i, 2 + 46 + 44 + 10 + 46 + 44 + 15 + j * 32});

                // draw ammo bars
                if (wi) {
                    int n;

                    if (!wi->usesAmmo())
                        continue;
                    if (wi->ammoCapacity() == 0)
                        n = 25;
                    else
                        n = 25 * wi->ammoRemaining() / wi->ammoCapacity();

                    g_System.drawFillRect({32 * i + 3, 46 + 44 + 10 + 46 + 44 + 15 + j * 32 + 23 + 2},
                        n, 5, menu_manager_->kMenuColorWhiteBlue);
                }
            }
        }
    } else {
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < 4; i++) {
                int s = 1601;

                g_SpriteMgr.drawSprite(s, {32 * i, 2 + 46 + 44 + 10 + 46 + 44 + 15 + j * 32});
            }

    }
}

/*!
 * Select the given agent.
 * \param agentNo Agent id
 * \param addToGroup If true, agent is added to the current selection.
 * If not, the selection is emptied and filled with the new agent.
 */
void GameplayMenu::selectAgent(size_t agentNo, bool addToGroup) {
    // TODO: when agent deselected and he was shooting, he should stop
    if (selection_.selectAgent(agentNo, addToGroup)) {
        updateSelectAll();
        centerMinimapOnLeader();
        highlightLeaderMarker();
        g_SoundMgr.play(fs_eng::SPEECH_SELECTED);
    }
}

/*!
 * Selects all agents.
 * \param invert If true, selects only the agents that were not already
 * selected.
 */
void GameplayMenu::selectAllAgents() {
    bool prv_state = isButtonSelectAllPressed_;
    isButtonSelectAllPressed_ = !isButtonSelectAllPressed_;
    selection_.selectAllAgents(isButtonSelectAllPressed_);
    updateSelectAll();
    if (isButtonSelectAllPressed_ != prv_state) {
        g_SoundMgr.play(fs_eng::SPEECH_SELECTED);
    }
}

/*!
 * Make the current leader marker blinks.
 * All other agents not.
 */
void GameplayMenu::highlightLeaderMarker()
{
    for (size_t i = fs_knl::Squad::kSlot1; i < fs_knl::Squad::kMaxSlot; i++) {
        // draw animation only for leader
        //mission_->sfxObjects(4 + i)->setDrawAllFrames(selection_.getLeaderSlot() == i);
        //mission_->sfxObjects(4 + i)->playMainAnimation();
        if (selection_.getLeaderSlot() == i) {
            mission_->sfxObjects(4 + i)->playMainAnimation();
        } else {
            mission_->sfxObjects(4 + i)->resetAnimation();
        }
    }
}

/**
 * Updating position for visual markers for all agents.
 * \return void
 *
 */
void GameplayMenu::updateMarkersPosition() {
    for (size_t i = 0; i < fs_knl::Squad::kMaxSlot; i++) {
        if (mission_->sfxObjects(i + 4)->isDrawable()) {
            fs_knl::PedInstance *pAgent = mission_->getSquad()->member(i);
            if (pAgent != NULL && pAgent->isAlive()) {
                fs_knl::TilePoint agentPos = pAgent->position();
                agentPos.ox -= 16;
                agentPos.oz += 256;

                mission_->sfxObjects(i + 4)->setPosition(agentPos);
            }
        }
    }
}

/*!
 * This method checks among the squad to see if an agent died and deselects him.
 */
void GameplayMenu::updateSelectionForDeadAgent(fs_knl::PedInstance *pPed) {
    // Deselects dead agent
    selection_.deselectAgent(pPed);
    // hide dead agent's marker
    mission_->sfxObjects(pPed->id() + 4)->setDrawable(false);

    // if selection is empty after agent's death
    // selects the first selectable agent
    if (selection_.size() == 0) {
        for (size_t i = fs_knl::Squad::kSlot1; i < fs_knl::Squad::kMaxSlot; i++) {
            if (selection_.selectAgent(i, false)) {
                // Agent has been selected -> quit
                break;
            }
        }
    }

    // anyway updates markers
    highlightLeaderMarker();
    updateSelectAll();
}

/*!
 * Updates the minimap.
 */
void GameplayMenu::centerMinimapOnLeader() {
    // Centers the minimap on the selection leader
    if (selection_.size() > 0) {
        fs_knl::PedInstance *pAgent = mission_->ped(selection_.getLeaderSlot());
        mm_renderer_.centerOn(pAgent);
    }
}

/*!
 * Update the select all button's state
 */
void GameplayMenu::updateSelectAll() {
    uint8_t nbAgentAlive = 0;
    // count the number of remaining agents
    for (size_t indx = 0; indx < fs_knl::Squad::kMaxSlot; indx++) {
        fs_knl::PedInstance *pAgent = mission_->getSquad()->member(indx);
        if (pAgent && pAgent->isAlive()) {
            nbAgentAlive++;
        }
    }

    // if number of agents alive is the same as number of selected agents
    // then button is pressed.
    isButtonSelectAllPressed_ = ((nbAgentAlive == selection_.size()
        && nbAgentAlive != 0) || nbAgentAlive == 1);
}

/*!
 *
 */
void GameplayMenu::handleWeaponSelection(uint8_t selectorIndex, bool ctrl) {
    fs_knl::PedInstance *pLeader = selection_.leader();

    if (selectorIndex < pLeader->numWeapons()) {
        fs_knl::WeaponInstance *wi = pLeader->weapon(selectorIndex);
        if (pLeader->selectedWeapon() == wi) {
            // Player clicked on an already selected weapon -> deselect
            selection_.deselectWeaponOfSameCategory(wi->getClass());
        } else {
            selection_.selectWeaponFromLeader(selectorIndex, ctrl);
        }
    }
    g_SoundMgr.play(fs_eng::SPEECH_SELECTED);
}

/**
 * Method to intercept game events.
 */
void GameplayMenu::onPoliceWarningEmittedEvent([[maybe_unused]] fs_knl::PoliceWarningEmittedEvent *pEvt) {
    if (canPlayPoliceWarnSound_) {
        // warn
        g_SoundMgr.play(fs_eng::PUTDOWN_WEAPON);
        canPlayPoliceWarnSound_ = false;
    }
}

void GameplayMenu::onAgentDiedEvent(fs_knl::AgentDiedEvent *pEvt) {
    LOG(Log::k_FLG_GAME, "GameplayMenu", "onAgentDiedEvent", ("AgentDiedEvent received"))
    // checking agents, if all are dead -> mission failed
    if (mission_->getSquad()->isAllDead()) {
        mission_->endWithStatus(fs_knl::Mission::kMissionStatusFailed);
    }

    // Anyway update selection
    updateSelectionForDeadAgent(pEvt->pPed);
}

void GameplayMenu::onShootingWeaponSelectedEvent(fs_knl::ShootingWeaponSelectedEvent *pEvt) {
    if (pEvt->isSelected) {
        LOG(Log::k_FLG_GAME, "GameplayMenu", "onShootingWeaponSelectedEvent", ("shooting weapon was selected"))
        fs_knl::PedInstance *pPedSource = pEvt->pPed;
        mission_->addArmedPed(pPedSource);
        for (size_t i = 0; i < mission_->numPeds(); i++) {
            fs_knl::PedInstance *pPed = mission_->ped(i);
            if (pPed != pPedSource) {
                pPed->behaviour().handleBehaviourEvent(fs_knl::Behaviour::kBehvEvtWeaponOut, pPedSource);
            }
        }
    } else {
        LOG(Log::k_FLG_GAME, "GameplayMenu", "onShootingWeaponSelectedEvent", ("shooting weapon was deselected"))
        fs_knl::PedInstance *pPedSource = pEvt->pPed;
        mission_->removeArmedPed(pPedSource);
        for (size_t i = 0; i < mission_->numPeds(); i++) {
            fs_knl::PedInstance *pPed = mission_->ped(i);
            if (pPed != pPedSource) {
                pPed->behaviour().handleBehaviourEvent(fs_knl::Behaviour::kBehvEvtWeaponCleared, pPedSource);
            }
        }
    }
}

/*!
 * Call when receiving the event that tells the mission has ended.
 * @param pEvt MissionEndedEvent
 */
void GameplayMenu::onMissionEndedEvent(fs_knl::MissionEndedEvent *pEvt) {
    if (pEvt->status == fs_knl::Mission::kMissionStatusCompleted) {
        LOG(Log::k_FLG_GAME, "Mission", "endWithStatus()", ("Mission succeeded"));
        g_SoundMgr.play(fs_eng::SPEECH_MISSION_COMPLETED);
        g_MusicMgr.playSong(fs_eng::MusicManager::kMusicSongMissionCompleted);
    } else if (pEvt->status == fs_knl::Mission::kMissionStatusFailed) {
        LOG(Log::k_FLG_GAME, "Mission", "endWithStatus()", ("Mission failed"));
        g_SoundMgr.play(fs_eng::SPEECH_MISSION_FAILED);
        g_MusicMgr.playSong(fs_eng::MusicManager::kMusicSongMissionFailed);
    }
}
