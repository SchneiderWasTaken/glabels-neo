//  TestUiStates.hpp
//
//  Copyright (C) 2026  gLabels Neo contributors
//
//  This file is part of gLabels Neo, a modified version of gLabels-qt.
//
//  gLabels Neo is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  gLabels Neo is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with gLabels Neo.  If not, see <http://www.gnu.org/licenses/>.
//

#ifndef TestUiStates_hpp
#define TestUiStates_hpp

#include <QtTest/QtTest>


///
/// Puts the main window into as many of its states as it can reach (tabs, selections of every object
/// kind, data source states, print page states, modal dialogs) in both colour schemes and two window
/// sizes, and writes a screenshot of each.  It checks nothing itself: the pictures are reviewed (by
/// people and by image models) for overflow and bad rendering.  Skipped unless GLABELS_UI_STATES names
/// an output folder (or GLABELS_README_SHOTS for the README Print-tab screenshots).
///
class TestUiStates : public QObject
{
        Q_OBJECT

private slots:
        void initTestCase();

        void captureEveryState();
        void captureReadmeFillShots();
};


#endif // TestUiStates_hpp
