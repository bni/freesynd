/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef SINGLETON_H
#define SINGLETON_H

// From _An Automatic Singleton Utility_ by Scott Bilas
// http://www.drizzle.com/~scottb/publish/gpgems1_singleton.htm
template<typename T> class Singleton {
    static T *singleton_;

public:
    Singleton() {
        assert(!singleton_);
        singleton_ = static_cast<T *> (this);
    }

    virtual ~Singleton() {
        assert(singleton_);
        singleton_ = 0;
    }

    static T &singleton() {
        assert(singleton_);
        return *singleton_;
    }

    static T *singletonPtr() {
        return singleton_;
    }
};

template<typename T> T *Singleton<T>::singleton_ = nullptr;

#endif
