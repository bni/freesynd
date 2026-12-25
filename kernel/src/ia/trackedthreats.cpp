/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/ia/trackedthreats.h"

#include <algorithm>
#include <utility>

#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/vehicle.h"

namespace fs_knl {

TrackedThreats::TrackedThreats() : timeSinceScan_(0), pAggressor_(nullptr), timeSinceAggression_(0) {}

void TrackedThreats::update(uint32_t elapsed, Mission *pMission, PedInstance *pObserver) {
    if (pObserver->isInVehicle()) {
        // A ped in a vehicle does not scan: once out, its first scan comes after its scan interval
        threats_.clear();
        pAggressor_ = nullptr;
        timeSinceScan_ = 0;
        return;
    }

    if (pAggressor_ != nullptr) {
        timeSinceAggression_ += elapsed;
        if (timeSinceAggression_ >= kAggressorForgetDelay) {
            pAggressor_ = nullptr;
        }
    }
    removeLostThreats(pObserver);

    // The scan interval is always positive
    const uint32_t scanInterval = static_cast<uint32_t>(pObserver->getScanInterval());
    timeSinceScan_ += elapsed;
    if (timeSinceScan_ >= scanInterval) {
        // Keep the overshoot so that scans keep their rhythm whatever the frame duration
        timeSinceScan_ = (timeSinceScan_ - scanInterval) % scanInterval;
        scan(pMission, pObserver);
    }
}

bool TrackedThreats::contains(PedInstance *pPed) const {
    return std::find(threats_.begin(), threats_.end(), pPed) != threats_.end();
}

PedInstance *TrackedThreats::firstWithin(PedInstance *pObserver, int range) const {
    auto it = std::ranges::find_if(threats_, [pObserver, range](PedInstance *pPed) {
        return pObserver->isCloseTo(pPed, range);
    });
    return it == threats_.end() ? nullptr : *it;
}

PedInstance *TrackedThreats::firstNotEngagedWithin(Mission *pMission, PedInstance *pObserver, int range,
        const std::vector<PedInstance *> &engaged) const {
    const std::vector<PedInstance *> teammatesAggressorsInDetection = teammatesAggressors(pMission, pObserver);

    PedInstance *pFirstWithin = nullptr;
    for (PedInstance *pPed : threats_) {
        if (!pObserver->isCloseTo(pPed, range)) {
            continue;
        }
        if (priorityOf(pPed, pObserver, teammatesAggressorsInDetection) != Priority::kOrdinary ||
                std::ranges::find(engaged, pPed) == engaged.end()) {
            return pPed;
        }
        if (pFirstWithin == nullptr) {
            pFirstWithin = pPed;
        }
    }
    return pFirstWithin;
}

void TrackedThreats::setAggressor(Mission *pMission, PedInstance *pObserver, PedInstance *pShooter) {
    pAggressor_ = pShooter;
    timeSinceAggression_ = 0;
    rank(pMission, pObserver);
}

void TrackedThreats::removeLostThreats(PedInstance *pObserver) {
    std::erase_if(threats_, [pObserver](PedInstance *pPed) { return !pObserver->isThreat(pPed); });
    if (pAggressor_ != nullptr && !pObserver->isThreat(pAggressor_)) {
        pAggressor_ = nullptr;
    }
}

void TrackedThreats::scan(Mission *pMission, PedInstance *pObserver) {
    threats_.clear();
    const int detectionRange = pObserver->getDetectionRange();
    for (size_t i = 0; i < pMission->numPeds(); i++) {
        PedInstance *pPed = pMission->ped(i);
        if (pPed != pObserver && pObserver->isThreat(pPed) && pObserver->isCloseTo(pPed, detectionRange)
                && hasLineOfSight(pMission, pObserver, pPed, detectionRange)) {
            threats_.push_back(pPed);
        }
    }

    rank(pMission, pObserver);
}

bool TrackedThreats::hasLineOfSight(Mission *pMission, PedInstance *pObserver, PedInstance *pTarget, int range) const {
    WorldPoint origin(pObserver->position());
    origin.z += pObserver->sizeZ() >> 1;
    WorldPoint target(pTarget->position());

    // A solid tile blocks sight.
    {
        WorldPoint tileTarget = target;
        uint8_t tileMask = pMission->checkBlockedByTile(origin, &tileTarget, false, range, nullptr);
        if (tileMask & (Mission::kBMaskBlockerBlockedByTile | Mission::kBMaskBlockerTargetOutOfMap)) {
            return false;
        }
    }

    // An object between the two blocks sight, unless it is the target itself or
    // the vehicle carrying the target.
    int dx = target.x - origin.x;
    int dy = target.y - origin.y;
    int dz = target.z - origin.z;
    double dist = sqrt((double)(dx * dx + dy * dy + dz * dz));
    if (dist == 0.0) {
        return true;
    }
    WorldPoint start = origin;
    WorldPoint end = target;
    MapObject *pBlocker = pMission->checkBlockedByObject(&start, &end, &dist, pObserver);
    if (pBlocker == nullptr || pBlocker == pTarget) {
        return true;
    }
    Vehicle *pVehicle = pTarget->inVehicle();
    return pVehicle != nullptr && pBlocker == pVehicle;
}

std::vector<PedInstance *> TrackedThreats::teammatesAggressors(Mission *pMission, PedInstance *pObserver) const {
    std::vector<PedInstance *> aggressors;
    if (!pMission->isTacticalNetworkMember(pObserver)) {
        return aggressors;
    }

    const int detectionRange = pObserver->getDetectionRange();
    for (PedInstance *pMember : pMission->tacticalNetwork()) {
        PedInstance *pAggressor = pMember->trackedThreats().aggressor();
        if (pMember != pObserver && pAggressor != nullptr && pObserver->isThreat(pAggressor) &&
                pObserver->isCloseTo(pAggressor, detectionRange)) {
            aggressors.push_back(pAggressor);
        }
    }
    return aggressors;
}

TrackedThreats::Priority TrackedThreats::priorityOf(PedInstance *pPed, PedInstance *pObserver,
        const std::vector<PedInstance *> &teammatesAggressorsInDetection) const {
    // Within the perception range, the aggressor has priority over the others, then come
    // the aggressors of the other members of the tactical network, then the other threats
    if (pPed == pAggressor_ && pObserver->isCloseTo(pAggressor_, pObserver->getPerceptionRange())) {
        return Priority::kOwnAggressor;
    }
    if (std::ranges::find(teammatesAggressorsInDetection, pPed) != teammatesAggressorsInDetection.end()) {
        return Priority::kTeammateAggressor;
    }
    return Priority::kOrdinary;
}

PedInstance *TrackedThreats::nearest(PedInstance *pObserver) const {
    PedInstance *pNearest = nullptr;
    double nearestDistance = 0.0;
    for (PedInstance *pThreat : threats_) {
        double distance = pObserver->distanceToPosition(WorldPoint(pThreat->position()));
        if (pNearest == nullptr || distance < nearestDistance) {
            pNearest = pThreat;
            nearestDistance = distance;
        }
    }
    return pNearest;
}

void TrackedThreats::rank(Mission *pMission, PedInstance *pObserver) {
    if (pAggressor_ != nullptr && !contains(pAggressor_)) {
        threats_.push_back(pAggressor_);
    }
    const std::vector<PedInstance *> teammatesAggressorsInDetection = teammatesAggressors(pMission, pObserver);
    for (PedInstance *pPed : teammatesAggressorsInDetection) {
        if (!contains(pPed)) {
            threats_.push_back(pPed);
        }
    }

    std::ranges::stable_sort(threats_, {},
            [this, pObserver, &teammatesAggressorsInDetection](PedInstance *pPed) {
        return std::make_pair(priorityOf(pPed, pObserver, teammatesAggressorsInDetection),
            pObserver->distanceToPosition(WorldPoint(pPed->position())));
    });

    // The number of threats tracked is never below 1
    const size_t maxThreats = static_cast<size_t>(pObserver->getNumberOfThreatsTracked());
    if (threats_.size() > maxThreats) {
        // The aggressor is always kept: ranked beyond the limit, it replaces the last kept threat
        const auto keptEnd = threats_.begin() + static_cast<std::ptrdiff_t>(maxThreats);
        const bool isAggressorLeftOut = pAggressor_ != nullptr &&
            std::find(threats_.begin(), keptEnd, pAggressor_) == keptEnd;
        threats_.resize(maxThreats);
        if (isAggressorLeftOut) {
            threats_.back() = pAggressor_;
        }
    }
}

}
