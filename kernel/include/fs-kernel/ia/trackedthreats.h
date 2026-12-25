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

#ifndef IA_TRACKEDTHREATS_H_
#define IA_TRACKEDTHREATS_H_

#include <cstdint>
#include <vector>

namespace fs_knl {
class Mission;
class PedInstance;

/*!
 * @brief The threats a ped is aware of, nearest first.
 *
 * The list is rebuilt at each scan, when the observer's scan interval has elapsed:
 * it holds the threats within the observer's detection range, sorted from nearest
 * to farthest and limited to the observer's number of threats tracked.
 * Line of sight is not checked and the distance takes height into account.
 * Between two scans, a threat that dies or stops being a threat is removed at once,
 * but a new threat is only added at the next scan.
 *
 * The observer may also have an aggressor: the last threat that hit it.
 * The aggressor is tracked even beyond the detection range and is always kept,
 * replacing the farthest threat when the list is full. Within the observer's
 * perception range, it comes first. Being hit updates the list at once.
 * After kAggressorForgetDelay without a new hit, the aggressor becomes an ordinary
 * threat, tracked at the next scans only while within the detection range.
 *
 * An observer that is a member of the tactical network also gives priority to the
 * aggressors of the other members that are within its detection range: they come
 * right after its own aggressor within perception range, nearest first, and before
 * the other threats. The number of threats tracked is applied after this ordering.
 *
 * An observer in a vehicle does not scan and tracks no threat. Once out, its first
 * scan comes after its scan interval.
 */
class TrackedThreats {
public:
    //! Time without a new hit after which the aggressor becomes an ordinary threat, in milliseconds
    static constexpr uint32_t kAggressorForgetDelay = 5000;

    /*!
     * @brief Creates an empty list, whose first scan comes after the observer's scan interval.
     */
    TrackedThreats();

    /*!
     * @brief Forgets the aggressor if it has not hit for the forget delay, removes the
     * threats that are no longer threats, then scans if the observer's scan interval has elapsed.
     * An observer in a vehicle forgets all its threats and its aggressor, and does not scan.
     * @param elapsed Time elapsed since the last update, in milliseconds
     * @param pMission Mission where the threats are looked for
     * @param pObserver The ped that tracks the threats
     */
    void update(uint32_t elapsed, Mission *pMission, PedInstance *pObserver);

    /*!
     * @brief Tells whether the given ped is tracked.
     * @param pPed The ped to look for
     * @return true if pPed is one of the tracked threats
     */
    bool contains(PedInstance *pPed) const;

    /*!
     * @brief Tells whether no threat is tracked.
     * @return true if the list is empty
     */
    bool isEmpty() const { return threats_.empty(); }

    /*!
     * @brief Returns the number of tracked threats.
     * @return The size of the list
     */
    size_t size() const { return threats_.size(); }

    /*!
     * @brief Returns the first of the tracked threats, the nearest at the last scan.
     * @return The first threat, or nullptr if no threat is tracked
     */
    PedInstance *first() const { return threats_.empty() ? nullptr : threats_.front(); }

    /*!
     * @brief Returns the first of the tracked threats within the given range of the observer.
     * @param pObserver The ped that tracks the threats
     * @param range The range around the observer
     * @return The first threat within range, or nullptr if there is none
     */
    PedInstance *firstWithin(PedInstance *pObserver, int range) const;

    /*!
     * @brief Returns the first of the tracked threats within the given range of the
     * observer, preferring a threat that is not already engaged.
     * The threats within range are walked in ranking order: a priority threat (the
     * observer's aggressor within its perception range, or the aggressor of another
     * member of the tactical network) is taken at once; otherwise the first threat
     * that is not in pEngaged is taken. If every threat within range is engaged,
     * the first one is returned, as firstWithin() does.
     * @param pMission Mission where the tactical network is looked for
     * @param pObserver The ped that tracks the threats
     * @param range The range around the observer
     * @param engaged The threats already engaged by others
     * @return The chosen threat, or nullptr if no threat is within range
     */
    PedInstance *firstNotEngagedWithin(Mission *pMission, PedInstance *pObserver, int range,
            const std::vector<PedInstance *> &engaged) const;

    /*!
     * @brief Returns the observer's aggressor, the last threat that hit it.
     * @return The aggressor, or nullptr if the observer has none
     */
    PedInstance *aggressor() const { return pAggressor_; }

    /*!
     * @brief Returns the tracked threat nearest to the observer.
     * @param pObserver The ped that tracks the threats
     * @return The nearest threat, or nullptr if no threat is tracked
     */
    PedInstance *nearest(PedInstance *pObserver) const;

    /*!
     * @brief Makes the given threat the observer's aggressor and updates the list at once.
     * The previous aggressor, if any, becomes an ordinary threat.
     * The forget delay restarts, even if pShooter was already the aggressor.
     * @param pMission Mission where the tactical network is looked for
     * @param pObserver The ped that tracks the threats, hit by pShooter
     * @param pShooter A threat to pObserver that has just hit it
     */
    void setAggressor(Mission *pMission, PedInstance *pObserver, PedInstance *pShooter);

    /*!
     * @brief Sorts the list again without scanning, for instance when the aggressor
     * of another member of the tactical network changes.
     * The aggressor and the aggressors of the other members within the detection range
     * are added if not tracked, then the number of threats tracked is applied.
     * @param pMission Mission where the tactical network is looked for
     * @param pObserver The ped that tracks the threats
     */
    void rank(Mission *pMission, PedInstance *pObserver);

private:
    //! Rebuilds the list from the threats within the observer's detection range
    void scan(Mission *pMission, PedInstance *pObserver);
    //! Returns true if the straight line between the observer and the target is
    //! clear of blocking tiles within the given range.
    bool hasLineOfSight(Mission *pMission, PedInstance *pObserver, PedInstance *pTarget, int range) const;
    //! Removes the peds that are no longer threats to the observer
    void removeLostThreats(PedInstance *pObserver);
    //! Returns the aggressors of the other members of the tactical network, if the
    //! observer is a member, that are threats within the observer's detection range
    std::vector<PedInstance *> teammatesAggressors(Mission *pMission, PedInstance *pObserver) const;

    //! Ranks of priority of a tracked threat, in the order of the list
    enum class Priority { kOwnAggressor, kTeammateAggressor, kOrdinary };
    //! Returns the priority of a threat, given the aggressors of the other members of
    //! the tactical network returned by teammatesAggressors()
    Priority priorityOf(PedInstance *pPed, PedInstance *pObserver,
            const std::vector<PedInstance *> &teammatesAggressorsInDetection) const;

private:
    //! Time elapsed since the last scan, in milliseconds
    uint32_t timeSinceScan_;
    //! The tracked threats, nearest first at the last scan
    std::vector<PedInstance *> threats_;
    //! The last threat that hit the observer, or nullptr
    PedInstance *pAggressor_;
    //! Time elapsed since the aggressor last hit the observer, in milliseconds
    uint32_t timeSinceAggression_;
};

}

#endif // IA_TRACKEDTHREATS_H_
