//  TestEditorBehaviour.cpp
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

#include "TestEditorBehaviour.hpp"

#include "barcode/Backends.hpp"
#include "merge/Record.hpp"
#include "model/Db.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"
#include "model/Variables.hpp"

#include <QApplication>

using namespace glabels;
using namespace glabels::model;


void TestEditorBehaviour::initTestCase()
{
        QCoreApplication::setOrganizationName( QStringLiteral( "glabels-test-editor-behaviour" ) );
        QCoreApplication::setApplicationName( QStringLiteral( "TestEditorBehaviour" ) );

        Settings::init();
        Db::init();
        barcode::Backends::init();
}


void TestEditorBehaviour::newBarcodeHasValidSampleData()
{
        // The default symbology is Code 39; its default digits are valid data.
        ModelBarcodeObject barcode;
        const QString sample = barcode.bcStyle().defaultDigits();
        QVERIFY( !sample.isEmpty() );
        QCOMPARE( barcode.bcStyle().fullId(), barcode::Backends::defaultStyle().fullId() );

        // The sample data is actually valid for the default barcode style.
        barcode.setBcData( sample );
        barcode.setSize( Distance::pt( 120 ), Distance::pt( 40 ) );
        merge::Record record;
        QVERIFY( barcode.isDataValidFor( record, Variables() ) );
}


void TestEditorBehaviour::textHitAreaShrinksWhenTextShortens()
{
        // The hit area of a text object is its rendered text, not its box.  After the text is
        // shortened the empty part of the box must no longer catch clicks, so the object behind
        // is reached again -- the behaviour the "box never shrinks" report asks for.
        ModelTextObject text;
        text.setPosition( Distance::pt( 10 ), Distance::pt( 10 ) );
        text.setSize( Distance::pt( 300 ), Distance::pt( 40 ) );

        // A point inside the box's right edge (well right of any short text, well left of 300pt).
        const Distance probeX = Distance::pt( 250 );
        const Distance probeY = Distance::pt( 30 );

        text.setText( QStringLiteral( "Hi" ) );
        QVERIFY( !text.isLocatedAt( 1.0, probeX, probeY ) );

        // Long text that wraps across the full box width reaches that far to the right.
        text.setText( QStringLiteral( "The quick brown fox jumps over the lazy dog and keeps on wrapping across the whole box line after line" ) );
        QVERIFY( text.isLocatedAt( 1.0, probeX, probeY ) );

        // Shorten it again: the hit area must shrink back with the text.
        text.setText( QStringLiteral( "Hi" ) );
        QVERIFY( !text.isLocatedAt( 1.0, probeX, probeY ) );
}


QTEST_MAIN( TestEditorBehaviour )