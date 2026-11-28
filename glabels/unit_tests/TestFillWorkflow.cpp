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
#include "model/PageRenderer.hpp"
#include "model/Settings.hpp"
#include "model/Variable.hpp"
#include "model/XmlLabelCreator.hpp"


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


void TestFillWorkflow::fillQuantityZeroPrintsNoLabels()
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

        // Two default rows, each quantity 1 and Print-checked.
        fv.addRowButton->click();
        fv.addRowButton->click();
        QCOMPARE( fv.fillRowCount(), 2 );

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );

        const auto qtyIndex = [&]( int row ) {
                return jobsModel->index( row, FillJobModel::QUANTITY_COLUMN );
        };

        // Quantity 0 is accepted and means "print none of this row".
        QVERIFY( jobsModel->setData( qtyIndex( 0 ), 0, Qt::EditRole ) );
        QCOMPARE( jobsModel->data( qtyIndex( 0 ), Qt::EditRole ).toInt(), 0 );

        // The row stays in the table.
        QCOMPARE( jobsModel->rowCount(), 2 );

        // Only the second row contributes labels: 0 + 1 = 1.
        QCOMPARE( jobsModel->checkedQuantity(), 1 );
        // Both rows are still checked rows.
        QCOMPARE( jobsModel->checkedCount(), 2 );

        // Printing is still available (one label will print).
        QVERIFY( fv.printButton->isEnabled() );

        // Setting the other row to 0 too means nothing prints.
        QVERIFY( jobsModel->setData( qtyIndex( 1 ), 0, Qt::EditRole ) );
        QCOMPARE( jobsModel->checkedQuantity(), 0 );
        QVERIFY( !fv.printButton->isEnabled() );

        // Negative and empty input still become 1, not 0.
        QVERIFY( jobsModel->setData( qtyIndex( 0 ), -3, Qt::EditRole ) );
        QCOMPARE( jobsModel->data( qtyIndex( 0 ), Qt::EditRole ).toInt(), 1 );
        QVERIFY( jobsModel->setData( qtyIndex( 0 ), QString(), Qt::EditRole ) );
        QCOMPARE( jobsModel->data( qtyIndex( 0 ), Qt::EditRole ).toInt(), 1 );
}


void TestFillWorkflow::fillRowFilterHidesWithoutChangingPrint()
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

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );

        // Three rows with a text column to filter on; the third has quantity 0.
        QStringList fields;
        fields << QStringLiteral( "name" );
        jobsModel->setFieldNames( fields );

        FillJob j0;
        j0.quantity = 1;
        j0.doPrint = true;
        j0.values.insert( QStringLiteral( "name" ), QStringLiteral( "Alpha Red" ) );
        FillJob j1;
        j1.quantity = 2;
        j1.doPrint = true;
        j1.values.insert( QStringLiteral( "name" ), QStringLiteral( "Beta Blue" ) );
        FillJob j2;
        j2.quantity = 0;
        j2.doPrint = true;
        j2.values.insert( QStringLiteral( "name" ), QStringLiteral( "Alpha Green" ) );
        QList<FillJob> jobs;
        jobs << j0 << j1 << j2;
        jobsModel->setJobs( jobs );
        QCOMPARE( jobsModel->rowCount(), 3 );

        // Baseline counts: labels 1 + 2 + 0, three checked rows.
        const int checkedQuantityBefore = jobsModel->checkedQuantity();
        const int checkedCountBefore = jobsModel->checkedCount();
        QCOMPARE( checkedQuantityBefore, 3 );
        QCOMPARE( checkedCountBefore, 3 );

        // No filter: text is empty and every row is visible.
        QCOMPARE( fv.rowFilter(), QString() );
        QVERIFY( !fv.jobsTable->isRowHidden( 0 ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 1 ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 2 ) );

        // "alpha" matches rows 0 and 2, hiding row 1 (case-insensitive).
        fv.setRowFilter( QStringLiteral( "alpha" ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 0 ) );
        QVERIFY( fv.jobsTable->isRowHidden( 1 ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 2 ) );

        // Filtering must not change checked state or print counts.
        QCOMPARE( jobsModel->checkedQuantity(), checkedQuantityBefore );
        QCOMPARE( jobsModel->checkedCount(), checkedCountBefore );

        // Check all / uncheck all still act on ALL rows, hidden or not.
        fv.uncheckAllRows();
        QCOMPARE( jobsModel->checkedCount(), 0 );
        fv.checkAllRows();
        QCOMPARE( jobsModel->checkedCount(), 3 );

        // Clearing the filter shows every row again.
        fv.setRowFilter( QString() );
        QVERIFY( !fv.jobsTable->isRowHidden( 0 ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 1 ) );
        QVERIFY( !fv.jobsTable->isRowHidden( 2 ) );
}


QTEST_MAIN( TestFillWorkflow )


void TestFillWorkflow::printingMovesStartPositionAndRemembersWhatWasPrinted()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );
        const int perSheet = model.frame()->nLabels();
        if ( perSheet < 4 )
        {
                QSKIP( "Needs a template with at least four labels per sheet." );
        }

        FillView fv;
        fv.setModel( &model );
        fv.addRowButton->click();
        fv.addRowButton->click();
        fv.addRowButton->click();

        const QByteArray before = fv.printSignature();
        QCOMPARE( fv.startPositionSpin->value(), 1 );

        // Three labels went out on a sheet: the next job starts at the fourth position
        fv.notePrinted( 3, true );
        QCOMPARE( fv.startPositionSpin->value(), 4 );
        QCOMPARE( fv.printSignature(), before );   // same rows: printing again is the same job

        // Filling the sheet wraps round to the first position of the next one
        fv.startPositionSpin->setValue( perSheet - 1 );
        fv.notePrinted( 3, true );
        QCOMPARE( fv.startPositionSpin->value(), 2 );

        // Roll printers have no sheet, so the position is left alone
        fv.startPositionSpin->setValue( 1 );
        fv.notePrinted( 3, false );
        QCOMPARE( fv.startPositionSpin->value(), 1 );

        // A different set of rows is a different job
        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );
        QVERIFY( jobsModel->setData( jobsModel->index( 0, FillJobModel::QUANTITY_COLUMN ), 5, Qt::EditRole ) );
        QVERIFY( fv.printSignature() != before );
}


void TestFillWorkflow::fillContinueNumberingFromLastJob()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );

        model.variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                        QStringLiteral( "serial" ),
                                                        QStringLiteral( "1" ),
                                                        model::Variable::Increment::PER_ITEM,
                                                        QStringLiteral( "1" ) ) );
        // A text counter keeps its text (string variables never advance), and
        // a fixed number never counts at all.
        model.variables().addVariable( model::Variable( model::Variable::Type::STRING,
                                                        QStringLiteral( "lot" ),
                                                        QStringLiteral( "B-07" ),
                                                        model::Variable::Increment::PER_ITEM,
                                                        QStringLiteral( "1" ) ) );
        model.variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                        QStringLiteral( "fixed" ),
                                                        QStringLiteral( "42" ),
                                                        model::Variable::Increment::NEVER,
                                                        QStringLiteral( "0" ) ) );

        // Model level: a fresh 3-label job runs the serial 1..3 and a job that
        // starts at 4 runs it 4..6 (both simple-project walks, like printing).
        model::PageRenderer renderer( &model );
        renderer.setNCopies( 3 );
        const QMap<QString,QString> end1 = renderer.simulatedVariableEndValues();
        QCOMPARE( end1.value( QStringLiteral( "serial" ) ), QStringLiteral( "4" ) );
        QCOMPARE( end1.value( QStringLiteral( "lot" ) ), QStringLiteral( "B-07" ) );
        QCOMPARE( end1.value( QStringLiteral( "fixed" ) ), QStringLiteral( "42" ) );

        renderer.setVariableStartValues( { { QStringLiteral( "serial" ), QStringLiteral( "4" ) } } );
        QCOMPARE( renderer.simulatedVariableEndValues().value( QStringLiteral( "serial" ) ),
                  QStringLiteral( "7" ) );

        // Per-copy and per-page semantics come straight from the renderer too:
        // per copy advances once per complete pass of records (once per fill job),
        // per page advances once per sheet boundary crossed.
        model.variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                        QStringLiteral( "copyCtr" ),
                                                        QStringLiteral( "100" ),
                                                        model::Variable::Increment::PER_COPY,
                                                        QStringLiteral( "1" ) ) );
        model.variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                        QStringLiteral( "pageCtr" ),
                                                        QStringLiteral( "10" ),
                                                        model::Variable::Increment::PER_PAGE,
                                                        QStringLiteral( "5" ) ) );
        renderer.setVariableStartValues( QMap<QString,QString>() );
        renderer.setNCopies( 3 * model.frame()->nLabels() );
        const QMap<QString,QString> endSheet = renderer.simulatedVariableEndValues();
        QCOMPARE( endSheet.value( QStringLiteral( "copyCtr" ) ),
                  QString::number( 100 + 3 * model.frame()->nLabels() ) );
        QCOMPARE( endSheet.value( QStringLiteral( "pageCtr" ) ), QStringLiteral( "25" ) );

        // Fill workflow: the option is off by default.
        FillView fv;
        fv.setModel( &model );
        QVERIFY( fv.continueNumberingCheck );
        QVERIFY( !fv.continueNumberingCheck->isChecked() );
        QVERIFY( fv.numberingStartValues().isEmpty() );

        fv.show();   // installs the fill merge and points the renderer at the ticked rows
        QVERIFY( dynamic_cast<FillMerge*>( model.merge() ) );
        QVERIFY( fv.continueNumberingCheck->isVisibleTo( &fv ) );

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );
        fv.addRowButton->click();
        QVERIFY( jobsModel->setData( jobsModel->index( 0, FillJobModel::QUANTITY_COLUMN ), 3, Qt::EditRole ) );
        QCOMPARE( jobsModel->checkedQuantity(), 3 );

        // Option off: two jobs, and both still start at 1.
        fv.notePrinted( 3, true );
        fv.notePrinted( 3, true );
        QVERIFY( fv.numberingStartValues().isEmpty() );
        QVERIFY( fv.nextValuesLabel->toolTip().contains( QStringLiteral( "serial = 1" ) ) );

        // Option on: job 1 prints 1..3, so the next job starts at 4 (and the
        // per-copy counter advanced exactly once: one pass of the records).
        fv.continueNumberingCheck->setChecked( true );
        fv.notePrinted( 3, true );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "serial" ) ), QStringLiteral( "4" ) );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "lot" ) ), QStringLiteral( "B-07" ) );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "copyCtr" ) ), QStringLiteral( "101" ) );
        QVERIFY( !fv.numberingStartValues().contains( QStringLiteral( "fixed" ) ) );
        QVERIFY( fv.nextValuesLabel->toolTip().contains( QStringLiteral( "serial = 4" ) ) );

        // Job 2 continues: it prints 4..6.
        fv.notePrinted( 3, true );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "serial" ) ), QStringLiteral( "7" ) );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "copyCtr" ) ), QStringLiteral( "102" ) );

        // Reset numbering returns to the label's initial values.
        QVERIFY( fv.resetNumberingButton->isEnabled() );
        fv.resetNumberingButton->click();
        QVERIFY( fv.numberingStartValues().isEmpty() );
        QVERIFY( fv.nextValuesLabel->toolTip().contains( QStringLiteral( "serial = 1" ) ) );

        // The label's own initial value was never touched.
        QCOMPARE( model.variables().value( QStringLiteral( "serial" ) ).initialValue(), QStringLiteral( "1" ) );
}


void TestFillWorkflow::fillContinueNumberingSavedXmlUnchanged()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );

        model.variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                        QStringLiteral( "serial" ),
                                                        QStringLiteral( "1" ),
                                                        model::Variable::Increment::PER_ITEM,
                                                        QStringLiteral( "1" ) ) );

        QByteArray before;
        model::XmlLabelCreator::writeBuffer( &model, before );
        QVERIFY( !before.isEmpty() );

        FillView fv;
        fv.setModel( &model );
        fv.show();
        QVERIFY( dynamic_cast<FillMerge*>( model.merge() ) );

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );
        fv.addRowButton->click();
        QVERIFY( jobsModel->setData( jobsModel->index( 0, FillJobModel::QUANTITY_COLUMN ), 3, Qt::EditRole ) );

        // Two jobs with continuation on: the serial carries 4 and then 7.
        fv.continueNumberingCheck->setChecked( true );
        fv.notePrinted( 3, true );
        fv.notePrinted( 3, true );
        QCOMPARE( fv.numberingStartValues().value( QStringLiteral( "serial" ) ), QStringLiteral( "7" ) );

        // The label's own values were never modified.
        QCOMPARE( model.variables().value( QStringLiteral( "serial" ) ).initialValue(), QStringLiteral( "1" ) );
        QCOMPARE( model.variables().value( QStringLiteral( "serial" ) ).value(), QStringLiteral( "1" ) );

        // And nothing extra is saved: the XML round trip is unchanged.
        fv.hide();   // restores the model's original merge

        QByteArray after;
        model::XmlLabelCreator::writeBuffer( &model, after );
        QCOMPARE( before, after );
}
