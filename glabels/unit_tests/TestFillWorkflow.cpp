//  TestFillWorkflow.cpp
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


#include "TestFillWorkflow.hpp"

#include "AppearanceModel.hpp"
#include "FillMerge.hpp"
#include "FillView.hpp"
#include "MainWindow.hpp"
#include "ribbon/RibbonBar.hpp"
#include "ribbon/RibbonTypes.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "merge/Record.hpp"
#include "model/Db.hpp"
#include "model/Model.hpp"
#include "model/Settings.hpp"


using namespace glabels;
using namespace glabels::ribbon;


void TestFillWorkflow::initTestCase()
{
        model::Settings::init();
        model::Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();
}


void TestFillWorkflow::dataTabDefaultsToFillForPlainLabel()
{
        MainWindow win;
        auto* model = new model::Model();
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model->setTmplate( templates.first() );
        win.setModel( model );

        // A plain label with no legacy merge keys opens the Data tab on the Fill sub-page.
        win.ribbonBar()->setCurrentTab( TabId::Data, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Fill ) );
}


void TestFillWorkflow::dataTabOpensMergeForLegacyMerge()
{
        MainWindow win;
        auto* model = new model::Model();
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model->setTmplate( templates.first() );

        // A legacy merge source with keys (e.g. a CSV file) must still open on Merge.
        auto* merge = new FillMerge();
        merge->setRecords( QStringList{ QStringLiteral( "name" ) }, QList<merge::Record>() );
        model->setMerge( merge );

        win.setModel( model );

        win.ribbonBar()->setCurrentTab( TabId::Data, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Merge ) );
}


void TestFillWorkflow::fillCheckAllUncheckAllAndZebraAvailability()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );

        FillView fv;
        fv.setModel( &model );

        // No rows staged yet: nothing would print, so Print and Zebra are unavailable.
        QVERIFY( !fv.zplButton->isEnabled() );
        QVERIFY( !fv.printButton->isEnabled() );

        // Two rows, Print-checked by default, restore availability.
        fv.addRowButton->click();
        fv.addRowButton->click();
        QCOMPARE( fv.fillRowCount(), 2 );
        QVERIFY( fv.zplButton->isEnabled() );
        QVERIFY( fv.printButton->isEnabled() );

        // Uncheck all -> nothing would print.
        fv.uncheckAllRows();
        QVERIFY( !fv.zplButton->isEnabled() );
        QVERIFY( !fv.printButton->isEnabled() );

        // Check all -> rows print again.
        fv.checkAllRows();
        QVERIFY( fv.zplButton->isEnabled() );
        QVERIFY( fv.printButton->isEnabled() );
}


QTEST_MAIN( TestFillWorkflow )
