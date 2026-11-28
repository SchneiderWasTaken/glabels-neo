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
#include "model/Size.hpp"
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

        // The hit area is read from the object itself, so the test does not depend on which fonts the
        // machine has (a fixed probe point only works with one font's metrics).
        auto hitWidth = [&]() { return text.naturalSize().w().pt(); };
        auto hitHeight = [&]() { return text.naturalSize().h().pt(); };

        text.setText( QStringLiteral( "Hi" ) );
        const double shortWidth = hitWidth();
        const double shortHeight = hitHeight();
        QVERIFY( shortWidth > 0 );
        QVERIFY( shortWidth < 150 );   // a short word does not catch clicks across the 300pt box

        // Long text that wraps fills more of the box: wider or taller than the short word
        text.setText( QStringLiteral( "The quick brown fox jumps over the lazy dog and keeps on wrapping across the whole box line after line" ) );
        QVERIFY( hitWidth() > shortWidth || hitHeight() > shortHeight );
        QVERIFY( hitWidth() > 150 );

        // Shorten it again: the hit area must shrink back with the text.
        text.setText( QStringLiteral( "Hi" ) );
        QCOMPARE( hitWidth(), shortWidth );
        QCOMPARE( hitHeight(), shortHeight );
        QVERIFY( !text.isLocatedAt( 1.0, Distance::pt( 10 + 250 ), Distance::pt( 10 + 20 ) ) );
}


void TestEditorBehaviour::overflowingTextDoesNotCatchClicksOutsideItsBox()
{
        // A long text in a small box overflows it.  The overflow is clipped (invisible), so it must not
        // be clickable either: clicks below the box belong to whatever is behind it.
        ModelTextObject text;
        text.setPosition( Distance::pt( 10 ), Distance::pt( 10 ) );
        text.setSize( Distance::pt( 120 ), Distance::pt( 24 ) );
        text.setText( QStringLiteral( "A long text that wraps over and over and over again until it is far taller than the box it sits in, "
                                      "line after line after line, so that most of it hangs below the bottom edge of the box." ) );

        // Inside the box: the first line is clickable
        QVERIFY( text.isLocatedAt( 1.0, Distance::pt( 10 + 20 ), Distance::pt( 10 + 6 ) ) );

        // Well below the box, where the overflowing lines would be: not clickable
        QVERIFY( !text.isLocatedAt( 1.0, Distance::pt( 10 + 20 ), Distance::pt( 10 + 24 + 30 ) ) );
        QVERIFY( !text.isLocatedAt( 1.0, Distance::pt( 10 + 60 ), Distance::pt( 10 + 24 + 80 ) ) );

        // After shortening the text the same holds
        text.setText( QStringLiteral( "Hi" ) );
        QVERIFY( !text.isLocatedAt( 1.0, Distance::pt( 10 + 20 ), Distance::pt( 10 + 24 + 30 ) ) );
}


QTEST_MAIN( TestEditorBehaviour )
