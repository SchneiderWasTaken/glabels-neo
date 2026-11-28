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
#include "ribbon/Backstage.hpp"
#include "ribbon/RibbonBar.hpp"
#include "ribbon/RibbonTypes.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "merge/Record.hpp"
#include "model/Db.hpp"
#include "model/FrameRect.hpp"
#include "model/Layout.hpp"
#include "model/ColorNode.hpp"
#include "model/Model.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelBoxObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/PageRenderer.hpp"
#include "model/Settings.hpp"
#include "model/Template.hpp"
#include "model/Variable.hpp"
#include "model/XmlLabelCreator.hpp"

#include <QAction>
#include <QApplication>
#include <QTimer>
#include <QCheckBox>
#include <QComboBox>
#include <QImage>
#include <QPainter>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QFile>
#include <QToolButton>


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


namespace
{
        // A 2 x 3 sheet with margins, so outlines and crop marks both draw something
        model::Template makeSheetTemplate()
        {
                model::Template tmpl( "Test", "FILL-6", "Fill test sheet",
                                      "US-Letter", model::Distance::in( 8.5 ), model::Distance::in( 11.0 ) );
                model::FrameRect frame( model::Distance::pt( 200 ), model::Distance::pt( 100 ),
                                        model::Distance::pt( 6 ), model::Distance::pt( 0 ), model::Distance::pt( 0 ) );
                frame.addLayout( model::Layout( 2, 3, model::Distance::pt( 54 ), model::Distance::pt( 54 ),
                                                model::Distance::pt( 220 ), model::Distance::pt( 120 ) ) );
                tmpl.addFrame( frame );
                return tmpl;
        }

        // A label with one ${name} field.  The field also drives a barcode (bars render without
        // fonts, which test machines may lack), and a box sits at the top left so the label is
        // not mirror-symmetric.
        void addNameText( model::Model& model )
        {
                auto* text = new model::ModelTextObject();
                text->setText( QStringLiteral( "${name}" ) );
                text->setPosition( model::Distance::pt( 6 ), model::Distance::pt( 6 ) );
                text->setSize( model::Distance::pt( 120 ), model::Distance::pt( 30 ) );
                model.addObject( text );

                auto* barcode = new model::ModelBarcodeObject();
                barcode->setBcData( QStringLiteral( "${name}" ) );
                barcode->setBcTextFlag( false );
                barcode->setPosition( model::Distance::pt( 20 ), model::Distance::pt( 40 ) );
                barcode->setSize( model::Distance::pt( 150 ), model::Distance::pt( 50 ) );
                model.addObject( barcode );

                auto* box = new model::ModelBoxObject();
                box->setPosition( model::Distance::pt( 4 ), model::Distance::pt( 4 ) );
                box->setSize( model::Distance::pt( 30 ), model::Distance::pt( 20 ) );
                box->setFillColorNode( model::ColorNode( QColor( Qt::black ) ) );
                model.addObject( box );
        }

        QImage renderFirstPage( const FillView& fv )
        {
                const QRectF r = fv.renderer().pageRect();
                QImage img( r.size().toSize(), QImage::Format_ARGB32 );
                img.fill( Qt::white );
                QPainter p( &img );
                fv.renderer().printPage( &p, 0 );
                p.end();
                return img;
        }
}


void TestFillWorkflow::printTabShowsTheFillPage()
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

        // The Print tab is the rows-and-print page (the former Data > Fill); there is no Data tab
        win.ribbonBar()->setCurrentTab( TabId::Print, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Print ) );
        QCOMPARE( win.pageStack()->currentWidget(), static_cast<QWidget*>( win.fillView() ) );
        QCOMPARE( win.pageStack()->count(), 5 );   // Welcome, Editor, Properties, Print, Deploy
}


void TestFillWorkflow::printPageBringsInLegacyMergeRecords()
{
        model::Model model;
        model.setTmplate( makeSheetTemplate() );
        addNameText( model );

        // A legacy merge with keys (e.g. a CSV file chosen on the old Merge page): it stays on
        // the model, and the Print page brings its selected records in as rows.
        auto* merge = new FillMerge();
        QList<merge::Record> records;
        for ( const QString& n : { QStringLiteral( "Ann" ), QStringLiteral( "Bob" ), QStringLiteral( "Cy" ) } )
        {
                merge::Record r;
                r.insert( QStringLiteral( "name" ), n );
                records.append( r );
        }
        merge->setRecords( QStringList{ QStringLiteral( "name" ) }, records );
        model.setMerge( merge );
        const int selected = model.merge()->selectedRecords().size();
        QVERIFY( selected > 0 );

        FillView fv;
        fv.setModel( &model );
        QCOMPARE( fv.fillRowCount(), 0 );
        fv.show();
        QCOMPARE( fv.fillRowCount(), selected );
        QVERIFY( fv.printButton->isEnabled() );

        // Leaving the page puts the legacy merge back on the model (it is saved with the label)
        fv.hide();
        QVERIFY( model.merge()->keys().contains( QStringLiteral( "name" ) ) );
        QCOMPARE( model.merge()->selectedRecords().size(), selected );
}


void TestFillWorkflow::printOptionsChangeWhatPrints()
{
        model::Model model;
        model.setTmplate( makeSheetTemplate() );
        addNameText( model );

        FillView fv;
        fv.setModel( &model );
        fv.show();   // installs the fill merge: the renderer prints the rows

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );
        QVERIFY( jobsModel->fieldNames().contains( QStringLiteral( "name" ) ) );
        QList<FillJob> jobs;
        for ( const QString& n : { QStringLiteral( "AAAA" ), QStringLiteral( "WWWW" ) } )
        {
                FillJob j;
                j.quantity = 1;
                j.doPrint  = true;
                j.values.insert( QStringLiteral( "name" ), n );
                jobs.append( j );
        }
        jobsModel->setJobs( jobs );
        fv.viewModeCombo->setCurrentIndex( 2 );   // All rows (refreshes the renderer)

        // Defaults are today's Fill behaviour: one copy, collated, contiguous, no extras
        QVERIFY( fv.copiesSpin && fv.collateCombo && fv.groupsCombo );
        QCOMPARE( fv.copiesSpin->value(), 1 );
        QCOMPARE( fv.collateCombo->currentIndex(), 0 );
        QCOMPARE( fv.groupsCombo->currentIndex(), 0 );
        QVERIFY( !fv.printOutlinesCheck->isChecked() );
        QVERIFY( !fv.printCropMarksCheck->isChecked() );
        QVERIFY( !fv.printReverseCheck->isChecked() );
        QVERIFY( !fv.collateCombo->isEnabled() );   // only with more than one copy
        QCOMPARE( fv.renderer().nItems(), 2 );
        QCOMPARE( fv.renderer().nPages(), 1 );
        const QImage baseline = renderFirstPage( fv );

        // Copies repeat the whole job
        fv.copiesSpin->setValue( 3 );
        QCOMPARE( fv.renderer().nItems(), 6 );
        QCOMPARE( fv.renderer().nPages(), 1 );
        QVERIFY( fv.collateCombo->isEnabled() );
        QVERIFY( fv.groupsCombo->isEnabled() );
        const QImage collated = renderFirstPage( fv );

        // Groups starting on a new page: three sets of two, one sheet each
        fv.groupsCombo->setCurrentIndex( 1 );
        QCOMPARE( fv.renderer().nItems(), 6 );
        QCOMPARE( fv.renderer().nPages(), 3 );
        fv.groupsCombo->setCurrentIndex( 0 );
        QCOMPARE( fv.renderer().nPages(), 1 );

        // Uncollated: AAAA AAAA AAAA WWWW WWWW WWWW instead of AAAA WWWW AAAA WWWW ...
        fv.collateCombo->setCurrentIndex( 1 );
        QCOMPARE( fv.renderer().nItems(), 6 );
        QVERIFY( renderFirstPage( fv ) != collated );
        fv.collateCombo->setCurrentIndex( 0 );
        QCOMPARE( renderFirstPage( fv ), collated );

        fv.copiesSpin->setValue( 1 );
        QCOMPARE( renderFirstPage( fv ), baseline );

        // Outlines, crop marks and reverse each change the printed page
        for ( QCheckBox* option : { fv.printOutlinesCheck, fv.printCropMarksCheck, fv.printReverseCheck } )
        {
                option->setChecked( true );
                QVERIFY2( renderFirstPage( fv ) != baseline, qPrintable( option->text() ) );
                option->setChecked( false );
                QVERIFY2( renderFirstPage( fv ) == baseline, qPrintable( option->text() ) );
        }

        // Start at position moves the job along the sheet
        fv.startPositionSpin->setValue( 6 );
        QCOMPARE( fv.renderer().nPages(), 2 );
}


void TestFillWorkflow::expandPreviewShowsTheWholeSheet()
{
        model::Model model;
        model.setTmplate( makeSheetTemplate() );

        FillView fv;
        fv.setRibbonHosted( true );
        fv.setModel( &model );
        fv.resize( 1200, 800 );
        fv.show();
        fv.addRowButton->click();

        QVERIFY( fv.expandPreviewButton );
        QVERIFY( !fv.isPreviewExpanded() );
        QCOMPARE( fv.expandPreviewButton->text(), QStringLiteral( "Expand preview" ) );
        QVERIFY( !fv.expandPreviewButton->toolTip().isEmpty() );
        QVERIFY( fv.jobsTable->isVisible() );
        const int smallWidth = fv.preview->width();

        fv.expandPreviewButton->click();
        QVERIFY( fv.isPreviewExpanded() );
        QCoreApplication::processEvents();
        QVERIFY( !fv.jobsTable->isVisible() );
        QCOMPARE( fv.expandPreviewButton->text(), QStringLiteral( "Back to rows" ) );
        // The page navigation and the preview mode stay reachable
        QVERIFY( fv.preview->isVisible() );
        QVERIFY( fv.pageSpin->isVisible() );
        QVERIFY( fv.viewModeCombo->isVisible() );
        QVERIFY( fv.preview->width() > smallWidth );

        // Still live: another row is another label on the sheet
        const int itemsBefore = fv.renderer().nItems();
        fv.addRowButton->click();
        QCOMPARE( fv.renderer().nItems(), itemsBefore + 1 );

        // Esc returns to the rows
        QTest::keyClick( &fv, Qt::Key_Escape );
        QVERIFY( !fv.isPreviewExpanded() );
        QCoreApplication::processEvents();
        QVERIFY( fv.jobsTable->isVisible() );
        QCOMPARE( fv.expandPreviewButton->text(), QStringLiteral( "Expand preview" ) );
}


void TestFillWorkflow::fileMenuExportsRowsOnlyWithRows()
{
        MainWindow win;
        auto* model = new model::Model();
        model->setTmplate( makeSheetTemplate() );
        win.setModel( model );

        auto findAction = [&win]( const QString& name ) -> QAction*
        {
                for ( QAction* a : win.allWindowActions() )
                {
                        if ( a->objectName() == name ) return a;
                }
                return nullptr;
        };

        QList<QAction*> exports;
        exports << findAction( QStringLiteral( "fileExportRowsCsvAction" ) );
#ifndef GLABELS_FILL_NO_XLSX
        exports << findAction( QStringLiteral( "fileExportRowsExcelAction" ) );
#else
        QVERIFY( !findAction( QStringLiteral( "fileExportRowsExcelAction" ) ) );
#endif
        for ( QAction* a : exports )
        {
                QVERIFY( a );
                QVERIFY2( win.backstage()->boundActions().contains( a ), qPrintable( a->text() ) );   // on File
                QVERIFY2( !a->isEnabled(), qPrintable( a->text() ) );   // no rows yet
        }

        // A row on the Print page enables them, from any tab
        win.ribbonBar()->setCurrentTab( TabId::Home, true );
        win.fillView()->addRowButton->click();
        QCOMPARE( win.fillView()->fillRowCount(), 1 );
        for ( QAction* a : exports )
        {
                QVERIFY2( a->isEnabled(), qPrintable( a->text() ) );
        }

        win.fillView()->clearButton->click();
        QCOMPARE( win.fillView()->fillRowCount(), 0 );
        for ( QAction* a : exports )
        {
                QVERIFY2( !a->isEnabled(), qPrintable( a->text() ) );
        }
}


void TestFillWorkflow::fillCheckAllUncheckAllAndPrintAvailability()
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

        // No rows staged yet: nothing would print, so Print and the system dialog are unavailable.
        QVERIFY( !fv.printButton->isEnabled() );
        QVERIFY( !fv.systemDialogButton->isEnabled() );

        // Two rows, Print-checked by default, restore availability.
        fv.addRowButton->click();
        fv.addRowButton->click();
        QCOMPARE( fv.fillRowCount(), 2 );
        QVERIFY( fv.printButton->isEnabled() );
        QVERIFY( fv.systemDialogButton->isEnabled() );

        // Uncheck all -> nothing would print.
        fv.uncheckAllRows();
        QVERIFY( !fv.printButton->isEnabled() );
        QVERIFY( !fv.systemDialogButton->isEnabled() );

        // Check all -> rows print again.
        fv.checkAllRows();
        QVERIFY( fv.printButton->isEnabled() );
        QVERIFY( fv.systemDialogButton->isEnabled() );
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

        // PDF output and virtual printers have no sheet: the position stays at 1 so the next file starts
        // with its first label (an advanced position left a blank block at the start of the next PDF)
        fv.startPositionSpin->setValue( 1 );
        fv.notePrinted( 3, true, PrintHistory::DestinationKind::None, QStringLiteral( "Microsoft Print to PDF" ) );
        QCOMPARE( fv.startPositionSpin->value(), 1 );
        fv.notePrinted( 3, true, PrintHistory::DestinationKind::None, QStringLiteral( "Microsoft XPS Document Writer" ) );
        QCOMPARE( fv.startPositionSpin->value(), 1 );
        // A real sheet printer does use up the labels
        fv.notePrinted( 3, true, PrintHistory::DestinationKind::None, QStringLiteral( "HP LaserJet 4000" ) );
        QCOMPARE( fv.startPositionSpin->value(), 4 );
        fv.startPositionSpin->setValue( 1 );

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


void TestFillWorkflow::fullScreenPreviewOpensALargeWindowOverTheSamePages()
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
        fv.addRowButton->click();
        fv.resize( 900, 700 );
        fv.show();
        QCoreApplication::processEvents();

        QVERIFY( fv.fullScreenPreviewButton != nullptr );

        // The window opens modally, is called "Print preview" and is large; it is closed from a timer
        bool seen = false;
        QSize size;
        QTimer poll;
        int tries = 0;
        QObject::connect( &poll, &QTimer::timeout, [&]()
        {
                QWidget* found = nullptr;
                for ( QWidget* w : QApplication::topLevelWidgets() )
                {
                        if ( w->isVisible() && w->windowTitle() == QStringLiteral( "Print preview" ) )
                        {
                                found = w;
                        }
                }
                if ( found )
                {
                        seen = true;
                        size = found->size();
                        found->close();
                        poll.stop();
                }
                else if ( ++tries > 60 )
                {
                        // Never appeared: stop waiting so the test fails instead of hanging
                        poll.stop();
                        QTimer::singleShot( 0, [&]() { QApplication::exit(); } );
                }
        } );
        poll.start( 100 );
        fv.fullScreenPreviewButton->click();
        QVERIFY( seen );
        QVERIFY( size.width() >= 600 && size.height() >= 400 );
}



void TestFillWorkflow::openingThePrintPageDoesNotModifyTheLabelAndSavingKeepsItsMerge()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );
        model.clearModified();
        const QString mergeIdBefore = model.merge()->id();

        FillView fv;
        fv.setRibbonHosted( true );
        fv.setModel( &model );
        fv.resize( 900, 700 );
        fv.show();   // the page takes the label's merge over while it is open
        QCoreApplication::processEvents();

        // Opening the page is not an edit
        QVERIFY( !model.isModified() );

        // Saving writes the label's own merge, not the page's stand-in
        QVERIFY( model.merge()->id() != mergeIdBefore );   // the stand-in is installed while shown
        fv.suspendMergeForSave();
        QCOMPARE( model.merge()->id(), mergeIdBefore );
        fv.resumeMergeAfterSave();
        QVERIFY( model.merge()->id() != mergeIdBefore );
        QVERIFY( !model.isModified() );

        // Leaving the page puts the label's merge back, still without marking it modified
        fv.hide();
        QCOMPARE( model.merge()->id(), mergeIdBefore );
        QVERIFY( !model.isModified() );
}


void TestFillWorkflow::aLabelWithoutFieldsStartsWithAFullSheetRow()
{
        model::Model model;
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        model.setTmplate( templates.first() );   // no objects, so no fields

        FillView fv;
        fv.setRibbonHosted( true );
        fv.setModel( &model );
        fv.resize( 900, 700 );
        fv.show();
        QCoreApplication::processEvents();

        // One row that fills a sheet: Print works at once, as it did on the old Print page
        QCOMPARE( fv.fillRowCount(), 1 );
        QCOMPARE( fv.jobsTable->model()->rowCount(), 1 );
        QVERIFY( fv.printButton->isEnabled() );
        auto* jobs = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobs );
        QCOMPARE( jobs->checkedQuantity(), model.frame()->nLabels() );
}


void TestFillWorkflow::fileSourceReadsTheFormatsTheOldMergeDialogKnew()
{
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }

        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        auto write = [&]( const QString& name, const QByteArray& bytes )
        {
                QFile f( dir.filePath( name ) );
                [&]{ QVERIFY( f.open( QIODevice::WriteOnly ) ); }();
                f.write( bytes );
                return f.fileName();
        };

        struct Case { QString file; QString format; QStringList columns; int rows; QString firstCell; };
        const QList<Case> cases = {
                { write( "a.json",  R"([{"sku":"A-1","price":2.5},{"sku":"B-2","price":3}])" ), QString(),
                  { "sku", "price" }, 2, "A-1" },
                { write( "b.jsonl", "{\"sku\":\"C-3\",\"qty\":4}\n{\"sku\":\"D-4\",\"qty\":5}\n" ), QString(),
                  { "sku", "qty" }, 2, "C-3" },
                { write( "c.txt",   "sku:qty\nE-5:6\nF-6:7\n" ), QStringLiteral( "colon" ),
                  { "sku", "qty" }, 2, "E-5" },
                { write( "d.csv",   "G-7,8\nH-8,9\n" ), QStringLiteral( "csv-nokeys" ),
                  { "1", "2" }, 2, "G-7" },
                { write( "e.csv",   "I-9;10\nJ-1;11\n" ), QStringLiteral( "csv-nokeys" ),
                  { "1", "2" }, 2, "I-9" },
        };

        for ( const auto& c : cases )
        {
                model::Model model;
                model.setTmplate( templates.first() );
                FillView fv;
                fv.setRibbonHosted( true );
                fv.setModel( &model );
                fv.show();
                QCoreApplication::processEvents();

                QString error;
                QVERIFY2( fv.importFile( c.file, c.format, &error ), qPrintable( c.file + ": " + error ) );
                // JSON objects have no key order, so compare the columns as a set
                QStringList got = model.sourceColumns(), want = c.columns;
                got.sort();
                want.sort();
                QCOMPARE( got, want );
                QCOMPARE( model.sourceRows().size(), c.rows );
                QCOMPARE( model.sourceRows().first().value( c.columns.first() ), c.firstCell );
        }
}


void TestFillWorkflow::aFileThatDoesNotMatchTheChosenFormatIsReported()
{
        const auto& templates = model::Db::templates();
        if ( templates.isEmpty() )
        {
                QSKIP( "No templates available in this build." );
        }
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        QFile f( dir.filePath( "broken.json" ) );
        QVERIFY( f.open( QIODevice::WriteOnly ) );
        f.write( "not json at all" );
        f.close();

        model::Model model;
        model.setTmplate( templates.first() );
        FillView fv;
        fv.setRibbonHosted( true );
        fv.setModel( &model );
        QString error;
        QVERIFY( !fv.importFile( f.fileName(), QString(), &error ) );
        QVERIFY( !error.isEmpty() );
}
