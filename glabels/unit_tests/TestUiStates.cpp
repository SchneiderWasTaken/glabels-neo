//  TestUiStates.cpp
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

#include "TestUiStates.hpp"

#include "AppearanceModel.hpp"
#include "FillView.hpp"
#include "LabelEditor.hpp"
#include "MainWindow.hpp"
#include "ribbon/ContentPanel.hpp"
#include "ribbon/RibbonBar.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "model/Db.hpp"
#include "model/FrameRect.hpp"
#include "model/Model.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelBoxObject.hpp"
#include "model/ModelLineObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"
#include "model/Template.hpp"
#include "model/XmlLabelParser.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

using namespace glabels;
using namespace glabels::model;


namespace
{

        Template makeTemplate()
        {
                Template tmpl( "Test", "STATE-1", "UI state test label",
                               "US-Letter", Distance::in( 8.5 ), Distance::in( 11.0 ) );
                FrameRect frame( Distance::pt( 252 ), Distance::pt( 144 ),
                                 Distance::pt( 6 ), Distance::pt( 0 ), Distance::pt( 0 ) );
                frame.addLayout( Layout( 2, 5, Distance::pt( 36 ), Distance::pt( 36 ),
                                         Distance::pt( 270 ), Distance::pt( 144 ) ) );
                tmpl.addFrame( frame );
                return tmpl;
        }


        ModelTextObject* addText( Model* mdl, const QString& text, double x, double y, double w )
        {
                auto* t = new ModelTextObject();
                t->setText( text );
                t->setPosition( Distance::pt( x ), Distance::pt( y ) );
                t->setSize( Distance::pt( w ), Distance::pt( 24 ) );
                mdl->addObject( t );
                return t;
        }


        /// A label with one of everything, using fields a data file may or may not have
        Model* makeLabel()
        {
                auto* mdl = new Model();
                mdl->setTmplate( makeTemplate() );
                addText( mdl, QStringLiteral( "${Student Name}" ), 12, 10, 140 );
                addText( mdl, QStringLiteral( "Price ${price}" ), 12, 40, 140 );
                auto* bc = new ModelBarcodeObject();
                bc->setBcData( QStringLiteral( "${SKU}" ) );
                bc->setPosition( Distance::pt( 12 ), Distance::pt( 72 ) );
                bc->setSize( Distance::pt( 140 ), Distance::pt( 40 ) );
                mdl->addObject( bc );
                auto* box = new ModelBoxObject();
                box->setPosition( Distance::pt( 170 ), Distance::pt( 10 ) );
                box->setSize( Distance::pt( 60 ), Distance::pt( 40 ) );
                mdl->addObject( box );
                auto* line = new ModelLineObject();
                line->setPosition( Distance::pt( 170 ), Distance::pt( 70 ) );
                line->setSize( Distance::pt( 60 ), Distance::pt( 0 ) );
                mdl->addObject( line );
                return mdl;
        }


        QAction* findAction( QWidget* root, const QString& textPart )
        {
                for ( auto* a : root->findChildren<QAction*>() )
                {
                        if ( a->text().remove( QLatin1Char( '&' ) ).contains( textPart, Qt::CaseInsensitive ) )
                        {
                                return a;
                        }
                }
                return nullptr;
        }


        QAbstractButton* findButton( QWidget* root, const QString& textPart )
        {
                for ( auto* b : root->findChildren<QAbstractButton*>() )
                {
                        if ( b->isVisibleTo( root ) &&
                             ( b->text().contains( textPart, Qt::CaseInsensitive ) ||
                               b->toolTip().contains( textPart, Qt::CaseInsensitive ) ||
                               b->accessibleName().contains( textPart, Qt::CaseInsensitive ) ) )
                        {
                                return b;
                        }
                }
                return nullptr;
        }


        struct Shooter
        {
                QString dir;
                int     count{ 0 };

                void shot( QWidget* w, const QString& name )
                {
                        QTest::qWait( 200 );
                        QCoreApplication::processEvents();
                        const QString file = dir + QLatin1Char( '/' ) + QString( "%1.png" ).arg( name );
                        if ( !w->grab().save( file ) )
                        {
                                qWarning() << "could not write" << file;
                        }
                        ++count;
                }

                /// Open a modal dialog through an action, grab it from a timer while it is up, then close it
                void modal( QWidget* win, const QString& actionText, const QString& name )
                {
                        QAction* a = findAction( win, actionText );
                        if ( !a || !a->isEnabled() )
                        {
                                qWarning() << "no enabled action" << actionText;
                                return;
                        }
                        QTimer::singleShot( 900, [this, name]()
                        {
                                if ( QWidget* w = QApplication::activeModalWidget() )
                                {
                                        const QString file = dir + QLatin1Char( '/' ) + QString( "%1.png" ).arg( name );
                                        w->grab().save( file );
                                        ++count;
                                        w->close();
                                }
                        } );
                        a->trigger();
                        QCoreApplication::processEvents();
                }
        };

}


void TestUiStates::initTestCase()
{
        // A private settings scope: never touch the user's real preferences or history
        QStandardPaths::setTestModeEnabled( true );
        QCoreApplication::setOrganizationName( QStringLiteral( "glabels-test-ui-states" ) );
        QCoreApplication::setApplicationName( QStringLiteral( "TestUiStates" ) );
        QSettings().clear();

        Settings::init();
        Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();
}


void TestUiStates::captureEveryState()
{
        const QString outDir = qEnvironmentVariable( "GLABELS_UI_STATES" );
        if ( outDir.isEmpty() )
        {
                QSKIP( "GLABELS_UI_STATES not set" );
        }

        QTemporaryDir tmp;
        QVERIFY( tmp.isValid() );
        const QString csvPath = tmp.filePath( QStringLiteral( "students.csv" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                f.write( "Student Name,Gender,SKU,Unit price,Qty,Email address of the parent or guardian\n"
                         "Alexandra,Female,A-1001,9.99,2,alexandra.longsurname@example.org\n"
                         "Benjamin,Male,B-2040,4.50,1,benjamin@example.org\n"
                         "Chloe,Female,C-3300,12.00,3,chloe@example.org\n"
                         "Dmitri,Male,D-0007,0.75,0,dmitri@example.org\n"
                         "Eloise,Female,E-9999,100.00,5,eloise@example.org\n"
                         "Farid,Male,F-1234,7.25,1,farid@example.org\n"
                         "Gwen,Female,G-4321,3.10,2,gwen@example.org\n"
                         "Hiro,Male,H-5555,8.80,1,hiro@example.org\n"
                         "Ines,Female,I-6060,1.99,4,ines@example.org\n"
                         "Jonas,Male,J-7070,6.60,1,jonas@example.org\n"
                         "Kira,Female,K-8080,2.20,2,kira@example.org\n"
                         "Leo,Male,L-9090,5.50,1,leo@example.org\n" );
        }

        struct Scheme { const char* name; Settings::ColorScheme scheme; };
        const Scheme schemes[] = { { "light", Settings::LIGHT_COLOR_SCHEME }, { "dark", Settings::DARK_COLOR_SCHEME } };
        const QSize sizes[] = { QSize( 1280, 800 ), QSize( 1440, 900 ) };

        int total = 0;
        for ( const auto& sc : schemes )
        {
                for ( const QSize& size : sizes )
                {
                        Settings::setColorScheme( sc.scheme );
                        QCoreApplication::processEvents();

                        Shooter s;
                        s.dir = QString( "%1/%2-%3x%4" ).arg( outDir, QString::fromLatin1( sc.name ) )
                                        .arg( size.width() ).arg( size.height() );
                        QDir().mkpath( s.dir );

                        {
                        MainWindow win;
                        win.resize( size );
                        win.show();
                        QCoreApplication::processEvents();
                        s.shot( &win, "01-welcome" );

                        // A label with one of everything, no data
                        Model* mdl = makeLabel();
                        win.setModel( mdl );
                        QCoreApplication::processEvents();
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::Home );
                        s.shot( &win, "02-home-nothing-selected" );

                        const auto objects = mdl->objectList();
                        const char* kinds[] = { "text", "text2", "barcode", "box", "line" };
                        for ( int i = 0; i < objects.size() && i < 5; ++i )
                        {
                                mdl->unselectAll();
                                mdl->selectObject( objects.at( i ) );
                                s.shot( &win, QString( "03-home-select-%1" ).arg( QString::fromLatin1( kinds[i] ) ) );
                        }
                        mdl->unselectAll();

                        s.shot( &win, "04-home-no-source-object-tab" );
                        mdl->selectObject( objects.first() );
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::Label );
                        s.shot( &win, "05-label-tab" );
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::View );
                        s.shot( &win, "06-view-tab" );
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::Help );
                        s.shot( &win, "07-help-tab" );
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::Print );
                        s.shot( &win, "08-print-tab-no-rows" );
                        win.ribbonBar()->setCurrentTab( ribbon::TabId::Home );
                        mdl->unselectAll();
                        }

                        MainWindow win;
                        win.resize( size );
                        win.show();
                        QCoreApplication::processEvents();

                        // The same label with a data file: needs-a-column, mapped, row preview
                        const char* kinds[] = { "text", "text2", "barcode", "box", "line" };
                        auto* fill = win.findChild<FillView*>();
                        if ( fill )
                        {
                                Model* mdl2 = makeLabel();
                                win.setModel( mdl2 );
                                QString importError;
                                if ( !fill->importFile( csvPath, QString(), &importError ) )
                                {
                                        qWarning() << "import failed:" << importError;
                                }
                                QTest::qWait( 400 );
                                win.ribbonBar()->setCurrentTab( ribbon::TabId::Home );
                                s.shot( &win, "10-home-file-source-needs-column" );

                                if ( auto* panel = win.contentPanel() )
                                {
                                        emit panel->columnChosen( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
                                        QTest::qWait( 300 );
                                        s.shot( &win, "11-home-file-source-mapped" );
                                        if ( auto* toggle = findButton( panel, QStringLiteral( "Fields you mapped" ) ) )
                                        {
                                                toggle->click();
                                                s.shot( &win, "12-home-mapped-fields-open" );
                                        }
                                        panel->revealDataSection();
                                }

                                const auto objs2 = mdl2->objectList();
                                for ( int i = 0; i < objs2.size() && i < 3; ++i )
                                {
                                        mdl2->unselectAll();
                                        mdl2->selectObject( objs2.at( i ) );
                                        s.shot( &win, QString( "13-home-source-select-%1" ).arg( QString::fromLatin1( kinds[i] ) ) );
                                }
                                mdl2->unselectAll();

                                win.ribbonBar()->setCurrentTab( ribbon::TabId::Print );
                                s.shot( &win, "20-print-tab-with-rows" );

                                QLineEdit* filter = nullptr;
                                for ( auto* le : fill->findChildren<QLineEdit*>() )
                                {
                                        if ( le->accessibleName() == QStringLiteral( "Filter rows" ) ) { filter = le; }
                                }
                                if ( filter )
                                {
                                        filter->setText( QStringLiteral( "male" ) );
                                        s.shot( &win, "21-print-tab-filtered" );
                                        filter->clear();
                                }

                                if ( auto* full = findButton( fill, QStringLiteral( "Full screen" ) ) )
                                {
                                        // Found by its title (it is not reported as the active modal widget offscreen),
                                        // polled until it is up, and always closed so that exec() returns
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
                                                if ( found && ++tries > 3 )
                                                {
                                                        found->grab().save( s.dir + QStringLiteral( "/22b-print-full-screen-preview.png" ) );
                                                        ++s.count;
                                                        found->close();
                                                        poll.stop();
                                                }
                                                else if ( tries > 80 || ( !found && ++tries > 80 ) )
                                                {
                                                        poll.stop();
                                                        QTimer::singleShot( 0, []() { QApplication::exit(); } );
                                                }
                                        } );
                                        poll.start( 100 );
                                        full->click();
                                        poll.stop();
                                }

                                if ( auto* expand = findButton( fill, QStringLiteral( "xpand" ) ) )
                                {
                                        expand->click();
                                        s.shot( &win, "22-print-tab-expanded-preview" );
                                        if ( auto* back = findButton( fill, QStringLiteral( "Back to rows" ) ) )
                                        {
                                                back->click();
                                        }
                                        else
                                        {
                                                QTest::keyClick( &win, Qt::Key_Escape );
                                        }
                                        QCoreApplication::processEvents();
                                }

                                s.modal( &win, QStringLiteral( "Print history" ), "23-dialog-print-history" );
                                win.ribbonBar()->setCurrentTab( ribbon::TabId::Home );
                        }

                        // Dialogs
                        s.modal( &win, QStringLiteral( "Variables" ), "30-dialog-variables" );
                        s.modal( &win, QStringLiteral( "Preferences" ), "31-dialog-preferences" );
                        s.modal( &win, QStringLiteral( "About" ), "32-dialog-about" );

                        total += s.count;
                }
        }

        qInfo() << "UI state screenshots written:" << total << "into" << outDir;
        QVERIFY( total > 0 );
}


void TestUiStates::captureReadmeFillShots()
{
        const QString outDir = qEnvironmentVariable( "GLABELS_README_SHOTS" );
        if ( outDir.isEmpty() )
        {
                QSKIP( "GLABELS_README_SHOTS not set" );
        }

        QDir().mkpath( outDir );
        Settings::setThemeScheme( QStringLiteral( "graphite" ) );

        const QString samplesDir = QStringLiteral( GLABELS_SOURCE_DIR "/docs/assets/samples/" );
        const QString labelPath  = samplesDir + QStringLiteral( "shipping-label-merge.glabels" );
        const QString csvPath    = samplesDir + QStringLiteral( "shipping-orders.csv" );

        struct Scheme { const char* name; Settings::ColorScheme scheme; };
        const Scheme schemes[] = {
                { "light", Settings::LIGHT_COLOR_SCHEME },
                { "dark",  Settings::DARK_COLOR_SCHEME }
        };

        for ( const auto& sc : schemes )
        {
                Settings::setColorScheme( sc.scheme );
                QCoreApplication::processEvents();

                MainWindow win;
                win.resize( 1440, 900 );
                win.show();
                QVERIFY( QTest::qWaitForWindowExposed( &win ) );

                Model* mdl = XmlLabelParser::readFile( labelPath );
                QVERIFY2( mdl != nullptr, qPrintable( QStringLiteral( "Failed to load %1" ).arg( labelPath ) ) );
                win.setModel( mdl );
                QCoreApplication::processEvents();

                auto* fill = win.findChild<FillView*>();
                QVERIFY( fill != nullptr );

                QString importError;
                QVERIFY2( fill->importFile( csvPath, QString(), &importError ),
                          qPrintable( QStringLiteral( "Failed to import %1: %2" ).arg( csvPath, importError ) ) );
                QTest::qWait( 300 );
                QCoreApplication::processEvents();

                win.ribbonBar()->setCurrentTab( ribbon::TabId::Print );
                QTest::qWait( 300 );
                QCoreApplication::processEvents();

                const QString outPath = outDir + QStringLiteral( "/fill-%1.png" ).arg( QString::fromLatin1( sc.name ) );
                QImage img = win.grab().toImage().convertToFormat( QImage::Format_RGB888 );
                QVERIFY( !img.isNull() );
                QVERIFY2( img.save( outPath, "PNG", 0 ), qPrintable( QStringLiteral( "Failed to save %1" ).arg( outPath ) ) );
        }

        Settings::setColorScheme( Settings::LIGHT_COLOR_SCHEME );
        QCoreApplication::processEvents();
}


QTEST_MAIN( TestUiStates )
