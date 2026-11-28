//  TestLayoutGeometry.hpp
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

#ifndef TestLayoutGeometry_hpp
#define TestLayoutGeometry_hpp


#include <QtTest/QtTest>


///
/// Layout geometry: the Content panel's Data-tab column cards must never be wider
/// than the viewport or clip their status ("Not on label" was cut to "Not on"), and
/// the reusable LayoutAssertions harness keeps every panel state and the MainWindow
/// Home tab free of overflow, clipped text, stray horizontal scrollbars and
/// overlapping siblings.
///
class TestLayoutGeometry : public QObject
{
        Q_OBJECT

private slots:
        void initTestCase();
        void cleanup();

        // Task 1: the card layout as a pure function
        void columnCardStatusIsNeverCutMidWord();
        void columnCardPrefersAPillOverTruncatingTheStatus();

        // Task 1: the reported bug, reproduced at the real panel width
        void dataTabCardsFitTheViewportWithASheetOfManyColumns();

        // Task 2: harness applied to the Content panel in its states, both themes
        void contentPanelStatesStayInsideThePanel();
        void contentPanelSurvivesBiggerFonts();

        // Task 2: harness applied to a MainWindow on the Home tab
        void mainWindowHomeTabNeverOverflows();
        void mainWindowEveryTabNeverOverflows();
};

#endif // TestLayoutGeometry_hpp
