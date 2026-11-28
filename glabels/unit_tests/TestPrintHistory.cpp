//  TestPrintHistory.cpp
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


#include "TestPrintHistory.hpp"

#include "AppearanceModel.hpp"
#include "FillJobModel.hpp"
#include "FillMerge.hpp"
#include "FillView.hpp"
#include "PrintHistory.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "model/Db.hpp"
#include "model/Model.hpp"
#include "model/Settings.hpp"

#include <QFile>
#include <QStandardPaths>
#include <QTextStream>


using namespace glabels;


namespace
{
        PrintHistory::Job makeJob( int seq )
        {
                PrintHistory::Job job;
                job.time = QDateTime::fromString( QStringLiteral( "2026-01-%1T10:00:00" ).arg( seq, 2, 10, QChar('0') ),
                                                  Qt::ISODate );
                job.labelName = QStringLiteral( "label-%1.glabels" ).arg( seq );
                job.brand = QStringLiteral( "Brand" );
                job.part  = QStringLiteral( "P-%1" ).arg( seq );
                job.printer = QStringLiteral( "TestPrinter" );
                job.kind = PrintHistory::DestinationKind::Printer;
                job.nLabels = seq;
                job.startPosition = 1;

                PrintHistory::Row row;
                row.quantity = seq;
                row.values.insert( QStringLiteral( "name" ), QStringLiteral( "Value %1" ).arg( seq ) );
                job.rows.append( row );
                return job;
        }
}


void TestPrintHistory::initTestCase()
{
        QCoreApplication::setOrganizationName( QStringLiteral( "glabels-test-print-history" ) );
        QCoreApplication::setApplicationName( QStringLiteral( "TestPrintHistory" ) );
        QStandardPaths::setTestModeEnabled( true );

        model::Settings::init();
        model::Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();

        // Start from a clean, enabled history.
        PrintHistory::clear();
        PrintHistory::setEnabled( true );
}


void TestPrintHistory::cleanup()
{
        PrintHistory::clear();
        PrintHistory::setEnabled( true );
}


void TestPrintHistory::appendAndReadBack()
{
        PrintHistory::record( makeJob( 1 ) );
        PrintHistory::record( makeJob( 2 ) );

        const auto jobs = PrintHistory::read();
        QCOMPARE( jobs.size(), 2 );

        // Newest first.
        QCOMPARE( jobs.at( 0 ).nLabels, 2 );
        QCOMPARE( jobs.at( 1 ).nLabels, 1 );

        QCOMPARE( jobs.at( 0 ).labelName, QStringLiteral( "label-2.glabels" ) );
        QCOMPARE( jobs.at( 0 ).brand, QStringLiteral( "Brand" ) );
        QCOMPARE( jobs.at( 0 ).part, QStringLiteral( "P-2" ) );
        QCOMPARE( jobs.at( 0 ).printer, QStringLiteral( "TestPrinter" ) );
        QCOMPARE( jobs.at( 0 ).kind, PrintHistory::DestinationKind::Printer );
        QCOMPARE( jobs.at( 0 ).rows.size(), 1 );
        QCOMPARE( jobs.at( 0 ).rows.at( 0 ).quantity, 2 );
        QCOMPARE( jobs.at( 0 ).rows.at( 0 ).values.value( QStringLiteral( "name" ) ), QStringLiteral( "Value 2" ) );
}


void TestPrintHistory::trimmingCapKeepsNewestJobs()
{
        // Write more than the 1000-job cap and confirm the newest survive.
        for ( int i = 1; i <= 1010; ++i )
        {
                PrintHistory::record( makeJob( i ) );
        }

        const auto jobs = PrintHistory::read();
        QCOMPARE( jobs.size(), 1000 );

        // Newest (highest nLabels) kept first.
        QCOMPARE( jobs.first().nLabels, 1010 );
        QCOMPARE( jobs.last().nLabels, 11 );
}


void TestPrintHistory::corruptLineIsSkipped()
{
        PrintHistory::record( makeJob( 1 ) );

        // Append a corrupt line by hand; the reader must skip it and still load the job.
        QFile file( PrintHistory::filePath() );
        QVERIFY( file.open( QIODevice::Append | QIODevice::Text ) );
        QTextStream out( &file );
        out << "this is not json\n";
        out << "{ also not json\n";
        file.close();

        const auto jobs = PrintHistory::read();
        QCOMPARE( jobs.size(), 1 );
        QCOMPARE( jobs.first().nLabels, 1 );
}


void TestPrintHistory::disabledSettingLogsNothing()
{
        PrintHistory::setEnabled( false );
        PrintHistory::record( makeJob( 1 ) );
        QVERIFY( PrintHistory::read().isEmpty() );

        PrintHistory::setEnabled( true );
        PrintHistory::record( makeJob( 2 ) );
        QCOMPARE( PrintHistory::read().size(), 1 );
}


void TestPrintHistory::reprintLoadsRowsIntoFillViewWithoutPrinting()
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

        // Two rows from a past job.
        PrintHistory::Row r0;
        r0.quantity = 1;
        r0.values.insert( QStringLiteral( "name" ), QStringLiteral( "Alpha" ) );
        PrintHistory::Row r1;
        r1.quantity = 3;
        r1.values.insert( QStringLiteral( "name" ), QStringLiteral( "Beta" ) );

        fv.loadJobRows( { r0, r1 } );

        QCOMPARE( fv.fillRowCount(), 2 );

        auto* jobsModel = qobject_cast<FillJobModel*>( fv.jobsTable->model() );
        QVERIFY( jobsModel );
        QCOMPARE( jobsModel->checkedCount(), 2 );          // both rows ticked
        QCOMPARE( jobsModel->checkedQuantity(), 4 );       // 1 + 3, no printing was involved
        QCOMPARE( jobsModel->jobAt( 0 )->values.value( QStringLiteral( "name" ) ), QStringLiteral( "Alpha" ) );
        QCOMPARE( jobsModel->jobAt( 1 )->values.value( QStringLiteral( "name" ) ), QStringLiteral( "Beta" ) );

        // loadJobRows never prints: no history entry is created by reprinting.
        QVERIFY( PrintHistory::read().isEmpty() );
}


QTEST_MAIN( TestPrintHistory )