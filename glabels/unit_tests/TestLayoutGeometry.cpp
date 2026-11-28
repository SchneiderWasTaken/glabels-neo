//  TestLayoutGeometry.cpp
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

#include "TestLayoutGeometry.hpp"

#include "LayoutAssertions.hpp"

#include "AppearanceModel.hpp"
#include "FillView.hpp"
#include "MainWindow.hpp"
#include "ribbon/RibbonBar.hpp"
#include "ribbon/ContentPanel.hpp"
#include "ribbon/RibbonTypes.hpp"
#include "theme/Theme.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "model/ColumnMatcher.hpp"
#include "model/Db.hpp"
#include "model/ExternalDataSource.hpp"
#include "model/FrameRect.hpp"
#include "model/Model.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"
#include "model/Template.hpp"
#include "model/Variable.hpp"

#include <QApplication>
#include <QLabel>
#include <QMap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QFile>
#include <QFontDatabase>
#include <QTabBar>
#include <QToolButton>

#include <functional>
#include <memory>


using namespace glabels;
using namespace glabels::model;
using namespace glabels::ribbon;
using namespace glabels::theme;
using namespace glabels::layouttest;


namespace
{

        Template makeTemplate()
        {
                Template tmpl( "Test", "LAYOUT-1", "Layout test label",
                               "US-Letter", Distance::in( 8.5 ), Distance::in( 11.0 ) );
                FrameRect frame( Distance::pt( 240 ), Distance::pt( 160 ),
                                 Distance::pt( 6 ), Distance::pt( 0 ), Distance::pt( 0 ) );
                frame.addLayout( Layout( 1, 1, Distance::pt( 36 ), Distance::pt( 36 ),
                                         Distance::pt( 240 ), Distance::pt( 160 ) ) );
                tmpl.addFrame( frame );
                return tmpl;
        }


        ExternalDataSource makeSheetSource()
        {
                ExternalDataSource src;
                src.kind           = model::ExternalSourceKind::GoogleSheets;
                src.spreadsheetId  = QStringLiteral( "1BxiMVs0XRA5nFMdKvBdBZjgmUUqptlbs74OgvE2upms" );
                src.googleAuthMode = model::GoogleAuthMode::PublicLink;
                src.refreshOnOpen     = false;   // never reach for the network from a test
                src.refreshBeforePrint = false;
                return src;
        }


        ExternalDataSource makeFileSource()
        {
                ExternalDataSource src;
                src.kind       = model::ExternalSourceKind::File;
                src.filePath   = QStringLiteral( "C:/tmp/roster export with a very long file name.csv" );
                src.fileFormat = QStringLiteral( "csv" );
                src.refreshOnOpen     = false;
                src.refreshBeforePrint = false;
                return src;
        }


        /// Ten columns with the shapes that stress the layout: long names, a control
        /// pair (Qty/Print) and a name that cannot be used as a ${...} token.
        QStringList longColumns()
        {
                return {
                        QStringLiteral( "Student Name" ),
                        QStringLiteral( "Email address of the parent or guardian" ),
                        QStringLiteral( "Student ID" ),
                        QStringLiteral( "Homeroom" ),
                        QStringLiteral( "Grade" ),
                        QStringLiteral( "Lunch balance" ),
                        QStringLiteral( "Parent phone" ),
                        QStringLiteral( "Qty" ),
                        QStringLiteral( "Print" ),
                        QStringLiteral( "Address: line 1" ),
                };
        }


        QList<QMap<QString,QString>> sheetRows( int n )
        {
                QList<QMap<QString,QString>> rows;
                for ( int i = 0; i < n; ++i )
                {
                        rows.append( {
                                { QStringLiteral( "Student Name" ),
                                  QStringLiteral( "Alexandra Montenegro-Fernandez %1" ).arg( i ) },
                                { QStringLiteral( "Email address of the parent or guardian" ),
                                  QStringLiteral( "alexandra.guardian%1@example-mail-provider.example" ).arg( i ) },
                                { QStringLiteral( "Student ID" ), QStringLiteral( "S-%1" ).arg( 1000 + i ) },
                                { QStringLiteral( "Homeroom" ), QStringLiteral( "Room 12" ) },
                                { QStringLiteral( "Grade" ), QStringLiteral( "4" ) },
                                { QStringLiteral( "Lunch balance" ), QStringLiteral( "12.50" ) },
                                { QStringLiteral( "Parent phone" ), QStringLiteral( "+1 (555) 010-2345" ) },
                                { QStringLiteral( "Qty" ), QStringLiteral( "1" ) },
                                { QStringLiteral( "Print" ), QStringLiteral( "yes" ) },
                                { QStringLiteral( "Address: line 1" ),
                                  QStringLiteral( "1200 Mountainview Elementary School Drive, Building C" ) },
                        } );
                }
                return rows;
        }


        /// Rows as the Fill view stores them: keyed by label field name
        QList<QMap<QString,QString>> fillRows( int n )
        {
                QList<QMap<QString,QString>> rows;
                for ( int i = 0; i < n; ++i )
                {
                        rows.append( {
                                { QStringLiteral( "Student Name" ), QStringLiteral( "Alexandra %1" ).arg( i ) },
                                { QStringLiteral( "price" ), QStringLiteral( "9.99" ) },
                                { QStringLiteral( "guardian" ), QStringLiteral( "parent@example.com" ) },
                        } );
                }
                return rows;
        }


        void addVariables( model::Model* model )
        {
                model->variables().addVariable( model::Variable( model::Variable::Type::STRING,
                                                                 QStringLiteral( "Classroom" ),
                                                                 QStringLiteral( "Room 12" ) ) );
                model->variables().addVariable( model::Variable( model::Variable::Type::INTEGER,
                                                                 QStringLiteral( "Counter" ),
                                                                 QStringLiteral( "1" ),
                                                                 model::Variable::Increment::PER_ITEM,
                                                                 QStringLiteral( "1" ) ) );
                model->variables().addVariable( model::Variable( model::Variable::Type::STRING,
                                                                 QStringLiteral( "Emergency contact of the guardian ( daytime )" ),
                                                                 QStringLiteral( "+1 (555) 010-2345" ) ) );
        }


        /// Label using fields that exercise every column-card status:
        /// "Student Name" matches exactly ("On label"), "price" can be mapped,
        /// "guardian" is only a suggestion ("Use ...").
        model::Model* makeSheetModel( bool withColumnMap )
        {
                auto* model = new model::Model();
                model->setTmplate( makeTemplate() );
                auto* text = new model::ModelTextObject();
                text->setText( QStringLiteral( "${Student Name} ${price} ${guardian}" ) );
                model->addObject( text );

                ExternalDataSource src = makeSheetSource();
                if ( withColumnMap )
                {
                        // "price" left blank is a mapped field; "guardian" still needs a column
                        src.columnMap.insert( QStringLiteral( "price" ), QString() );
                }
                model->setExternalDataSource( src );
                model->setSourceData( longColumns(), sheetRows( 40 ) );
                model->setFillRows( fillRows( 30 ) );
                addVariables( model );
                return model;
        }


        model::Model* makeFileModel()
        {
                auto* model = new model::Model();
                model->setTmplate( makeTemplate() );
                auto* text = new model::ModelTextObject();
                text->setText( QStringLiteral( "${Student Name} ${price}" ) );
                model->addObject( text );
                model->setExternalDataSource( makeFileSource() );
                model->setSourceData( longColumns(), sheetRows( 40 ) );
                model->setFillRows( fillRows( 30 ) );
                addVariables( model );
                return model;
        }


        model::Model* makeEmptyModel()
        {
                auto* model = new model::Model();
                model->setTmplate( makeTemplate() );
                addVariables( model );
                return model;
        }


        void applyTheme( Mode mode )
        {
                Theme::instance().setMode( mode );
                Theme::instance().applyToApplication();
        }


        /// The theme's fonts are pixel-locked (uiFont sets a pixel size, so the stored
        /// application font size is ignored), so a bigger system font is emulated by
        /// scaling the application font: the stylesheet-driven widgets (buttons, plain
        /// labels, checkboxes) follow it.  1.0 restores the theme default.
        void applyFontScale( qreal scale )
        {
                QApplication::setFont( Theme::instance().uiFont( qRound( 13 * scale ) ) );
        }


        void waitPanelSettled()
        {
                // The panel rebuilds its Data section on an 80 ms single-shot timer
                QTest::qWait( 200 );
        }


        QWidget* cardFor( const ContentPanel* panel, const QString& column )
        {
                for ( QWidget* w : panel->findChildren<QWidget*>() )
                {
                        if ( w->isVisibleTo( panel ) &&
                             w->accessibleName().startsWith( QStringLiteral( "Column %1," ).arg( column ) ) )
                        {
                                return w;
                        }
                }
                return nullptr;
        }


        QToolButton* mappedToggleOf( ContentPanel* panel )
        {
                for ( auto* t : panel->findChildren<QToolButton*>() )
                {
                        if ( t->isVisibleTo( panel ) &&
                             t->accessibleName().startsWith( QStringLiteral( "Fields you mapped" ) ) )
                        {
                                return t;
                        }
                }
                return nullptr;
        }

}


void TestLayoutGeometry::initTestCase()
{
        QCoreApplication::setOrganizationName( QStringLiteral( "glabels-test-layout-geometry" ) );
        QCoreApplication::setApplicationName( QStringLiteral( "TestLayoutGeometry" ) );

        model::Settings::init();
        model::Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();

        applyTheme( Mode::Light );
}


void TestLayoutGeometry::cleanup()
{
        // Leave a reproducible environment: light theme, theme-default font
        applyTheme( Mode::Light );
        applyFontScale( 1.0 );
}


///
/// The card status ("Not on label", "On label", "Fills ${price}", "Quantity"...)
/// keeps its full text at the real panel width, in both themes; whenever it cannot,
/// it ends in an ellipsis -- it is never cut mid-word.
///
void TestLayoutGeometry::columnCardStatusIsNeverCutMidWord()
{
        const QStringList statuses = {
                QStringLiteral( "Not on label" ),
                QStringLiteral( "On label" ),
                QStringLiteral( "Fills ${price}" ),
                QStringLiteral( "Quantity" ),
                QStringLiteral( "Print flag" ),
                QStringLiteral( "Rename to use" ),
        };

        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                applyTheme( mode );

                // The real card widths: 299px body without a vertical scrollbar, 287px with
                // it, and a few tighter ones for the pill/ellipsis paths
                for ( const int width : { 299, 287, 255, 200, 160, 120 } )
                {
                        for ( const QString& status : statuses )
                        {
                                const ColumnCardLayout card = layoutColumnCard(
                                        width, QStringLiteral( "Student Name" ),
                                        QStringLiteral( "Alexandra" ), status,
                                        Theme::instance().uiFont( 12, 600 ),
                                        Theme::instance().uiFont( 11, 500 ),
                                        Theme::instance().uiFont( 11, 400 ) );

                                QVERIFY2( card.statusText == status ||
                                          card.statusText.endsWith( QChar( 0x2026 ) ) ||
                                          card.statusText.endsWith( QStringLiteral( "..." ) ),
                                          qPrintable( QStringLiteral( "'%1' became '%2' at width %3 (%4)" )
                                                              .arg( status, card.statusText )
                                                              .arg( width )
                                                              .arg( mode == Mode::Light ? "light" : "dark" ) ) );

                                QVERIFY( !card.statusRect.isNull() );
                                QVERIFY( card.statusRect.right() <= width );
                        }
                }
        }

        // At the real panel width the shipped statuses keep their full text: on the top
        // line when it is wide enough, as a pill under the name otherwise.  Never elided.
        applyTheme( Mode::Light );
        for ( const int width : { 299, 287, 255 } )
        {
                for ( const QString& status : statuses )
                {
                        const ColumnCardLayout card = layoutColumnCard(
                                width, QStringLiteral( "Student Name" ), QStringLiteral( "Alexandra" ), status,
                                Theme::instance().uiFont( 12, 600 ), Theme::instance().uiFont( 11, 500 ),
                                Theme::instance().uiFont( 11, 400 ) );
                        QCOMPARE( card.statusText, status );
                }
        }
}


///
/// Long names elide; when the top line is too tight for both, the status moves to a
/// small pill on the sample line instead of being truncated.
///
void TestLayoutGeometry::columnCardPrefersAPillOverTruncatingTheStatus()
{
        const QFont nameFont   = Theme::instance().uiFont( 12, 600 );
        const QFont statusFont = Theme::instance().uiFont( 11, 500 );
        const QFont sampleFont = Theme::instance().uiFont( 11, 400 );

        // A long column name elides with an ellipsis, never mid-word.  Whether the card
        // manages one line depends on the real font metrics, so expect the measured value.
        const QString longName = QStringLiteral( "Email address of the parent or guardian" );
        const QString shortStatus = QStringLiteral( "Not on label" );
        const int avail = 287 - 32 - 16;
        const bool expectPillForShortStatus =
                QFontMetrics( statusFont ).horizontalAdvance( shortStatus ) + 4 + 8 + 80 > avail;
        const ColumnCardLayout longNameCard = layoutColumnCard( 287, longName, QStringLiteral( "parent@example.com" ),
                                                                 shortStatus, nameFont, statusFont, sampleFont );
        QVERIFY( longNameCard.nameText != longName );
        QVERIFY( longNameCard.nameText.endsWith( QChar( 0x2026 ) ) ||
                 longNameCard.nameText.endsWith( QStringLiteral( "..." ) ) );
        QVERIFY( longNameCard.nameText.startsWith( QStringLiteral( "Email" ) ) );
        QCOMPARE( longNameCard.statusText, shortStatus );
        QCOMPARE( longNameCard.statusOnSecondLine, expectPillForShortStatus );

        // A status too wide for the top line moves under the name as a pill, unelided.
        // Built from the real metrics: wide enough to force the pill, small enough to fit it.
        QString wideStatus = QStringLiteral( "Fills ${Student Name}, ${price}, ${guardian}" );
        while ( QFontMetrics( statusFont ).horizontalAdvance( wideStatus ) > 200 )
        {
                wideStatus.chop( 6 );
        }
        const int wideStatusAdvance = QFontMetrics( statusFont ).horizontalAdvance( wideStatus );
        QVERIFY( wideStatusAdvance + 4 + 8 + 80 > avail );   // pill mode is chosen
        const ColumnCardLayout pillCard = layoutColumnCard( 287, longName, QStringLiteral( "sample" ),
                                                            wideStatus, nameFont, statusFont, sampleFont );
        QCOMPARE( pillCard.statusOnSecondLine, true );
        QCOMPARE( pillCard.drawPill, true );
        QCOMPARE( pillCard.statusText, wideStatus );
        QVERIFY( pillCard.statusRect.width() <= avail );
        QVERIFY( pillCard.nameRect.width() > pillCard.statusRect.width() );

        // Only a status wider than the whole card ends in an ellipsis
        const ColumnCardLayout hugeCard = layoutColumnCard( 120, QStringLiteral( "Qty" ), QString(),
                                                            QStringLiteral( "Fills ${a}, ${b}, ${c}, ${d}" ),
                                                            nameFont, statusFont, sampleFont );
        QVERIFY( hugeCard.statusText != QStringLiteral( "Fills ${a}, ${b}, ${c}, ${d}" ) );
        QVERIFY( hugeCard.statusText.endsWith( QChar( 0x2026 ) ) ||
                 hugeCard.statusText.endsWith( QStringLiteral( "..." ) ) );

        // The sample line yields its width to the pill
        QVERIFY( pillCard.sampleRect.isValid() );
        QVERIFY( pillCard.sampleRect.right() < pillCard.statusRect.left() );
}


///
/// The reported bug: with a Google Sheet of many columns and long names, the column
/// cards were wider than the visible panel and the status was clipped to "Not on".
/// At the real panel width, with the vertical scrollbar forced by the row count,
/// every card now fits the viewport and nothing needs a horizontal scrollbar.
///
void TestLayoutGeometry::dataTabCardsFitTheViewportWithASheetOfManyColumns()
{
        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                for ( const int height : { 700, 520 } )
                {
                        applyTheme( mode );

                        auto* model = makeSheetModel( false );
                        ContentPanel panel;
                        panel.setModel( model );
                        panel.setSourceStatus(
                                QStringLiteral( "Grade 4 homeroom class list — fall semester roster (draft) — Mountainview Elementary" ),
                                QStringLiteral( "Synced · last refreshed 12 minutes ago · 42 columns, 350 rows" ),
                                false, false );
                        panel.resize( Metrics::contentPanel, height );
                        panel.show();
                        QTRY_VERIFY_WITH_TIMEOUT( cardFor( &panel, QStringLiteral( "Student Name" ) ) != nullptr, 3000 );

                        QScrollArea* scroll = panel.findChild<QScrollArea*>();
                        QVERIFY( scroll != nullptr );
                        QWidget* body = scroll->widget();
                        QVERIFY( body != nullptr );

                        // Enough rows to force the vertical scrollbar...
                        QVERIFY2( scroll->verticalScrollBar()->isVisible(),
                                  "the test needs enough content for the vertical scrollbar to appear" );
                        // ...which may not cost any card its right edge
                        QCOMPARE( scroll->horizontalScrollBar()->maximum(), 0 );
                        QCOMPARE( body->width(), scroll->viewport()->width() );

                        for ( const QString& column : longColumns() )
                        {
                                QWidget* card = cardFor( &panel, column );
                                QVERIFY2( card != nullptr, qPrintable( QStringLiteral( "no card for %1" ).arg( column ) ) );
                                QVERIFY2( card->width() <= scroll->viewport()->width(),
                                          qPrintable( QStringLiteral( "card '%1' is %2px wide, viewport is %3px" )
                                                              .arg( column )
                                                              .arg( card->width() )
                                                              .arg( scroll->viewport()->width() ) ) );
                        }

                        // The statuses the cards paint are the full ones
                        QVERIFY( cardFor( &panel, QStringLiteral( "Student Name" ) )
                                 ->accessibleName().endsWith( QStringLiteral( ", On label" ) ) );
                        QVERIFY( cardFor( &panel, QStringLiteral( "Student ID" ) )
                                 ->accessibleName().endsWith( QStringLiteral( ", Not on label" ) ) );
                        QVERIFY( cardFor( &panel, QStringLiteral( "Qty" ) )
                                 ->accessibleName().endsWith( QStringLiteral( ", Quantity" ) ) );
                        QVERIFY( cardFor( &panel, QStringLiteral( "Print" ) )
                                 ->accessibleName().endsWith( QStringLiteral( ", Print flag" ) ) );
                        QVERIFY( cardFor( &panel, QStringLiteral( "Address: line 1" ) )
                                 ->accessibleName().endsWith( QStringLiteral( ", Rename to use" ) ) );

                        verifyLayout( &panel, QSize( Metrics::contentPanel, height ) );

                        panel.hide();
                        delete model;
                }
        }
}


///
/// The Content panel in its states: no source; a source with rows; needs-a-column
/// with the long "Use ..." suggestion; mapped fields open; a file source; every
/// object editor page; variables present.  Both themes, both a tall and a short panel.
///
void TestLayoutGeometry::contentPanelStatesStayInsideThePanel()
{
        const struct { const char* name; std::function<model::Model*()> make; } states[] = {
                { "no-source",       [] { return makeEmptyModel(); } },
                { "sheet-with-rows", [] { return makeSheetModel( false ); } },
                { "needs-a-column",  [] { return makeSheetModel( false ); } },
                { "mapped-open",     [] { return makeSheetModel( true ); } },
                { "file-source",     [] { return makeFileModel(); } },
        };

        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                for ( const int height : { 700, 520 } )
                {
                        applyTheme( mode );

                        for ( const auto& state : states )
                        {
                                auto* model = state.make();
                                ContentPanel panel;
                                panel.installControls( ContentPanel::TransplantedControls{} );
                                panel.setModel( model );
                                panel.setSourceStatus(
                                        QStringLiteral( "Grade 4 homeroom class list — fall semester roster (draft copy)" ),
                                        QStringLiteral( "Synced · last refreshed 12 minutes ago · 42 columns, 350 rows" ),
                                        false, false );
                                panel.resize( Metrics::contentPanel, height );
                                panel.show();

                                if ( qstrcmp( state.name, "no-source" ) == 0 )
                                {
                                        panel.revealDataSection();
                                }
                                else
                                {
                                        QTRY_VERIFY_WITH_TIMEOUT(
                                                cardFor( &panel, QStringLiteral( "Student Name" ) ) != nullptr, 3000 );
                                }

                                if ( qstrcmp( state.name, "needs-a-column" ) == 0 )
                                {
                                        // ${guardian} suggests the longest column name: the "Use ..." row
                                        QTRY_VERIFY_WITH_TIMEOUT( [&panel]() {
                                                for ( auto* b : panel.findChildren<QPushButton*>() )
                                                {
                                                        if ( b->isVisibleTo( &panel ) &&
                                                             b->text().startsWith( QStringLiteral( "Use " ) ) )
                                                        {
                                                                return true;
                                                        }
                                                }
                                                return false; }(), 3000 );
                                }

                                if ( qstrcmp( state.name, "mapped-open" ) == 0 )
                                {
                                        QToolButton* toggle = nullptr;
                                        QTRY_VERIFY_WITH_TIMEOUT( ( toggle = mappedToggleOf( &panel ) ) != nullptr, 3000 );
                                        toggle->click();
                                        waitPanelSettled();
                                }

                                verifyLayout( &panel, QSize( Metrics::contentPanel, height ) );

                                // The object pages: text, barcode, image, shape, line.  A linked
                                // source would move shapes and lines back to the Data tab, so the
                                // object tab is forced back for an honest audit of the page.
                                if ( qstrcmp( state.name, "sheet-with-rows" ) == 0 )
                                {
                                        const struct { SelectionKind kind; } pages[] = {
                                                { SelectionKind::Text },
                                                { SelectionKind::Barcode },
                                                { SelectionKind::Image },
                                                { SelectionKind::Box },
                                                { SelectionKind::Line },
                                        };
                                        for ( const auto& page : pages )
                                        {
                                                panel.setSelectionKind( page.kind );
                                                if ( auto* tabs = panel.findChild<QTabBar*>() )
                                                {
                                                        tabs->setCurrentIndex( 0 );
                                                }
                                                waitPanelSettled();
                                                verifyLayout( &panel, QSize( Metrics::contentPanel, height ) );
                                        }
                                }

                                panel.hide();
                                delete model;
                        }
                }
        }
}


///
/// The theme's fonts are pixel-locked, so a bigger system font is emulated by scaling
/// the application font (what the stylesheet-driven widgets follow).  The heaviest
/// panel state must still not clip at 1.25x and 1.5x.
///
/// The offscreen test platform has no system fonts ("Inter" falls back to Qt's default,
/// roughly twice as wide as production Segoe UI), so 1.5x here means ~2.25x.  The one
/// survivor is the "Show row data" checkbox: a checkbox cannot elide its label, and at
/// that extreme width its text (270px) cannot fit the 300px panel; with production
/// fonts it needs ~135px.  It stays allow-listed so the rest stays strict.
///
void TestLayoutGeometry::contentPanelSurvivesBiggerFonts()
{
        layouttest::LayoutAuditOptions scaleOptions;
        scaleOptions.allowList = { QStringLiteral( "QCheckBox{Show row data}" ) };

        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                for ( const qreal scale : { 1.25, 1.5 } )
                {
                        applyTheme( mode );
                        applyFontScale( scale );

                        auto* model = makeSheetModel( true );
                        ContentPanel panel;
                        panel.setModel( model );
                        panel.setSourceStatus(
                                QStringLiteral( "Grade 4 homeroom class list — fall semester roster (draft copy)" ),
                                QStringLiteral( "Synced · last refreshed 12 minutes ago · 42 columns, 350 rows" ),
                                false, false );
                        panel.resize( Metrics::contentPanel, 700 );
                        panel.show();
                        QTRY_VERIFY_WITH_TIMEOUT( cardFor( &panel, QStringLiteral( "Student Name" ) ) != nullptr, 3000 );

                        // Data tab: columns, needs-a-column, mapped fields open
                        QToolButton* toggle = nullptr;
                        QTRY_VERIFY_WITH_TIMEOUT( ( toggle = mappedToggleOf( &panel ) ) != nullptr, 3000 );
                        toggle->click();
                        waitPanelSettled();
                        verifyLayout( &panel, QSize( Metrics::contentPanel, 700 ), scaleOptions );

                        // Object tab: the text editor page with its variables
                        panel.setSelectionKind( SelectionKind::Text );
                        waitPanelSettled();
                        verifyLayout( &panel, QSize( Metrics::contentPanel, 700 ), scaleOptions );

                        panel.hide();
                        delete model;
                }
        }

        applyFontScale( 1.0 );
}


///
/// A whole MainWindow on the Home tab at two sizes and in both themes.  Violations
/// outside the Content panel are documented in `knownMainWindowViolations` and
/// allow-listed, so the list stays visible in the test output but the suite stays
/// green while they are fixed by their owners.
///
void TestLayoutGeometry::mainWindowHomeTabNeverOverflows()
{
        // Known violations, measured on the Home tab (the ContentPanel is NOT in here:
        // its own audits above must stay strict).  Entry: Class[objectName] or Class{text}.
        // The test platform's fallback font is ~2x wider than production Segoe UI, which
        // is what pushes these over their owner-designed widths.
        const QStringList knownMainWindowViolations = {
                // RibbonStatusBar zoom percentage: 44px slot vs "222%" needing 48px here
                // (production: ~30px).  Owner: ribbon/RibbonStatusBar.cpp.
                QStringLiteral( "QLabel{%}" ),
        };

        layouttest::LayoutAuditOptions options;
        options.allowList = knownMainWindowViolations;
        // The label editor canvas scrolls when zoomed in; that is its purpose
        options.allowHorizontalScrollFor = { QStringLiteral( "QScrollArea" ) };

        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                for ( const QSize size : { QSize( 1280, 800 ), QSize( 1440, 900 ) } )
                {
                        applyTheme( mode );

                        MainWindow win;
                        auto* model = makeSheetModel( false );
                        win.setModel( model );   // the window takes ownership of the model
                        win.resize( size );

                        const QStringList violations =
                                layouttest::auditLayout( &win, size, options );
                        QVERIFY2( violations.isEmpty(),
                                  qPrintable( QStringLiteral( "MainWindow %1x%2 (%3):\n%4" )
                                                      .arg( size.width() ).arg( size.height() )
                                                      .arg( mode == Mode::Light ? "light" : "dark" )
                                                      .arg( violations.join( QStringLiteral( "\n" ) ) ) ) );
                }
        }
}


///
/// Every ribbon tab of the main window (Label, Print with 12 rows loaded from a file, View, Help), at two sizes
/// and in both themes, through the same audit: nothing clipped, overflowing or overlapping.
///
void TestLayoutGeometry::mainWindowEveryTabNeverOverflows()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath = dir.filePath( QStringLiteral( "rows.csv" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                f.write( "SKU,Unit price,Qty\n" );
                for ( int i = 1; i <= 12; ++i )
                {
                        f.write( QStringLiteral( "A-%1,%2.50,%3\n" ).arg( 1000 + i ).arg( i ).arg( 1 + i % 3 ).toUtf8() );
                }
        }

        layouttest::LayoutAuditOptions options;
        options.allowList = {
                // RibbonStatusBar zoom percentage (see mainWindowHomeTabNeverOverflows)
                QStringLiteral( "QLabel{%}" ),
        };
        options.allowHorizontalScrollFor = { QStringLiteral( "QScrollArea" ) };

        const struct { ribbon::TabId tab; const char* name; } tabs[] = {
                { ribbon::TabId::Label, "Label" },
                { ribbon::TabId::Print, "Print" },
                { ribbon::TabId::View,  "View" },
                { ribbon::TabId::Help,  "Help" },
        };

        const bool realFonts = !QFontDatabase::families().isEmpty();
        if ( !realFonts )
        {
                qWarning() << "No fonts installed: text-clipped findings are skipped, the rest still counts";
        }

        QStringList all;
        for ( const Mode mode : { Mode::Light, Mode::Dark } )
        {
                for ( const QSize size : { QSize( 1280, 800 ), QSize( 1440, 900 ) } )
                {
                        applyTheme( mode );

                        MainWindow win;
                        auto* model = makeSheetModel( false );
                        win.setModel( model );
                        win.resize( size );
                        win.show();
                        QCoreApplication::processEvents();

                        QString importError;
                        if ( auto* fill = win.findChild<FillView*>() )
                        {
                                fill->importFile( csvPath, QString(), &importError );
                        }

                        for ( const auto& t : tabs )
                        {
                                win.ribbonBar()->setCurrentTab( t.tab );
                                QCoreApplication::processEvents();
                                QTest::qWait( 150 );
                                const QStringList v = layouttest::auditLayout( &win, size, options );
                                for ( const QString& line : v )
                                {
                                        // Without any installed font the platform's fallback is about twice as wide as the real
                                        // UI font, so text-width findings only mean something with real fonts; containment,
                                        // scroll-bar and overlap findings always count
                                        if ( !realFonts && line.contains( QStringLiteral( "text-clipped" ) ) )
                                        {
                                                continue;
                                        }
                                        all << QStringLiteral( "[%1 %2x%3 %4] %5" ).arg( QString::fromLatin1( t.name ) )
                                                .arg( size.width() ).arg( size.height() )
                                                .arg( mode == Mode::Light ? "light" : "dark", line );
                                }
                        }
                }
        }
        QVERIFY2( all.isEmpty(), qPrintable( all.join( QStringLiteral( "\n" ) ) ) );
}


QTEST_MAIN( TestLayoutGeometry )

