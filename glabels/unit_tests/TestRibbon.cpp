//  TestRibbon.cpp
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


#include "TestRibbon.hpp"

#include "AppearanceModel.hpp"
#include "FillView.hpp"
#include "MainWindow.hpp"
#include "PrintView.hpp"
#include "PropertiesView.hpp"
#include "VariablesView.hpp"
#include "ribbon/Backstage.hpp"
#include "ribbon/ContentPanel.hpp"
#include "ribbon/RibbonBar.hpp"
#include "ribbon/RibbonButton.hpp"
#include "ribbon/RibbonColorDecorator.hpp"
#include "ribbon/RibbonGroup.hpp"
#include "ribbon/RibbonTab.hpp"
#include "ribbon/RibbonTypes.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "model/Db.hpp"
#include "model/Model.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"
#include "model/Template.hpp"

#include <QAction>
#include <QDialog>
#include <QMenuBar>
#include <QSet>
#include <QTimer>


using namespace glabels;
using namespace glabels::ribbon;


void TestRibbon::initTestCase()
{
        model::Settings::init();
        model::Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();
}


void TestRibbon::tabPageMapping()
{
        QCOMPARE( pageForTab( TabId::Home ), std::optional<PageId>( PageId::Editor ) );
        QCOMPARE( pageForTab( TabId::Label ), std::optional<PageId>( PageId::Properties ) );
        QCOMPARE( pageForTab( TabId::Print ), std::optional<PageId>( PageId::Print ) );
        QCOMPARE( pageForTab( TabId::Deploy ), std::optional<PageId>( PageId::Deploy ) );

        // View and Help stay on the current page (SPEC 3.2)
        QVERIFY( !pageForTab( TabId::View ).has_value() );
        QVERIFY( !pageForTab( TabId::Help ).has_value() );

        // Contextual tabs map back to Editor
        QCOMPARE( pageForTab( TabId::ContextText ), std::optional<PageId>( PageId::Editor ) );
        QCOMPARE( pageForTab( TabId::ContextBarcode ), std::optional<PageId>( PageId::Editor ) );
        QCOMPARE( pageForTab( TabId::ContextImage ), std::optional<PageId>( PageId::Editor ) );
        QCOMPARE( pageForTab( TabId::ContextShape ), std::optional<PageId>( PageId::Editor ) );
        QCOMPARE( pageForTab( TabId::ContextLine ), std::optional<PageId>( PageId::Editor ) );

        // Page -> Tab mapping
        QCOMPARE( tabForPage( PageId::Editor ), TabId::Home );
        QCOMPARE( tabForPage( PageId::Properties ), TabId::Label );
        QCOMPARE( tabForPage( PageId::Print ), TabId::Print );
        QCOMPARE( tabForPage( PageId::Deploy ), TabId::Deploy );
}


void TestRibbon::contextualTabVisibilityAndActivation()
{
        // Selection -> contextual tab mapping
        QCOMPARE( contextualTabForSelection( SelectionKind::Text ), std::optional<TabId>( TabId::ContextText ) );
        QCOMPARE( contextualTabForSelection( SelectionKind::Barcode ), std::optional<TabId>( TabId::ContextBarcode ) );
        QCOMPARE( contextualTabForSelection( SelectionKind::Image ), std::optional<TabId>( TabId::ContextImage ) );
        QCOMPARE( contextualTabForSelection( SelectionKind::Box ), std::optional<TabId>( TabId::ContextShape ) );
        QCOMPARE( contextualTabForSelection( SelectionKind::Ellipse ), std::optional<TabId>( TabId::ContextShape ) );
        QCOMPARE( contextualTabForSelection( SelectionKind::Line ), std::optional<TabId>( TabId::ContextLine ) );
        QVERIFY( !contextualTabForSelection( SelectionKind::None ).has_value() );
        QVERIFY( !contextualTabForSelection( SelectionKind::Multiple ).has_value() );

        // Visibility rules (SPEC 5.3)
        QVERIFY( shouldShowContextualTab( PageId::Editor, SelectionKind::Text ) );
        QVERIFY( shouldShowContextualTab( PageId::Editor, SelectionKind::Barcode ) );
        QVERIFY( !shouldShowContextualTab( PageId::Editor, SelectionKind::None ) );
        QVERIFY( !shouldShowContextualTab( PageId::Editor, SelectionKind::Multiple ) );
        QVERIFY( !shouldShowContextualTab( PageId::Welcome, SelectionKind::Text ) );
        QVERIFY( !shouldShowContextualTab( PageId::Properties, SelectionKind::Text ) );
        QVERIFY( !shouldShowContextualTab( PageId::Print, SelectionKind::Text ) );
        QVERIFY( !shouldShowContextualTab( PageId::Deploy, SelectionKind::Text ) );

        // Single-clicking an object on Home does NOT steal tab focus
        QCOMPARE( resolveTabOnSelectionChange( TabId::Home, PageId::Editor, SelectionKind::Text, false ),
                  TabId::Home );

        // Creating or double-clicking an object DOES activate its contextual tab
        QCOMPARE( resolveTabOnSelectionChange( TabId::Home, PageId::Editor, SelectionKind::Text, true ),
                  TabId::ContextText );
        QCOMPARE( resolveTabOnSelectionChange( TabId::Home, PageId::Editor, SelectionKind::Barcode, true ),
                  TabId::ContextBarcode );

        // Switching selection type while already on a contextual tab follows the new type
        QCOMPARE( resolveTabOnSelectionChange( TabId::ContextText, PageId::Editor, SelectionKind::Barcode, false ),
                  TabId::ContextBarcode );
        QCOMPARE( resolveTabOnSelectionChange( TabId::ContextBarcode, PageId::Editor, SelectionKind::Box, false ),
                  TabId::ContextShape );

        // Deselecting or selecting multiple while on a contextual tab falls back to Home
        QCOMPARE( resolveTabOnSelectionChange( TabId::ContextText, PageId::Editor, SelectionKind::None, false ),
                  TabId::Home );
        QCOMPARE( resolveTabOnSelectionChange( TabId::ContextShape, PageId::Editor, SelectionKind::Multiple, false ),
                  TabId::Home );

        // Leaving Editor while on a contextual tab falls back to that page's tab
        QCOMPARE( resolveTabOnSelectionChange( TabId::ContextText, PageId::Print, SelectionKind::Text, false ),
                  TabId::Print );
}


void TestRibbon::tooltipAndMnemonicFormatting()
{
        QCOMPARE( stripMnemonic( QStringLiteral( "&Save" ) ), QStringLiteral( "Save" ) );
        QCOMPARE( stripMnemonic( QStringLiteral( "Save &As..." ) ), QStringLiteral( "Save As..." ) );
        QCOMPARE( stripMnemonic( QStringLiteral( "Line && Fill" ) ), QStringLiteral( "Line & Fill" ) );

        QAction act( QStringLiteral( "&Save" ) );
        act.setShortcut( QKeySequence( Qt::CTRL | Qt::Key_S ) );
        act.setStatusTip( QStringLiteral( "Save current project" ) );

        const QString tip = formatActionTooltip( &act );
        QVERIFY( tip.contains( QStringLiteral( "Save" ) ) );
        QVERIFY( tip.contains( QStringLiteral( "Save current project" ) ) );
        QVERIFY( !tip.contains( QStringLiteral( "&Save" ) ) );
}


void TestRibbon::mainWindowCommandMapCoverage()
{
        MainWindow win;

        // Menu bar is removed (SPEC 3.1)
        QVERIFY( win.menuBar()->actions().isEmpty() );

        // Welcome mode initially
        QVERIFY( win.ribbonBar()->isWelcomeMode() );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Welcome ) );

        // Every QAction registered in MainWindow must appear in the ribbon or backstage
        const QList<QAction*> allActions = win.allWindowActions();
        QVERIFY( !allActions.isEmpty() );

        QSet<QAction*> covered;
        for ( QAction* a : win.ribbonBar()->allBoundActions() )
        {
                covered.insert( a );
        }
        for ( QAction* a : win.backstage()->boundActions() )
        {
                covered.insert( a );
        }

        QStringList missing;
        for ( QAction* a : allActions )
        {
                if ( !covered.contains( a ) )
                {
                        missing.append( a->text() );
                }
        }
        QVERIFY2( missing.isEmpty(),
                  qPrintable( QStringLiteral( "Unbound MainWindow actions: %1" ).arg( missing.join( ", " ) ) ) );

        // Hard rule: Barcode contextual tab has NO Effects/Shadow group; Text/Image/Shape/Line DO
        auto hasGroupNamed = [&win]( TabId tabId, const QString& title ) -> bool
        {
                RibbonTab* t = win.ribbonBar()->tab( tabId );
                if ( !t ) return false;
                for ( RibbonGroup* g : t->groups() )
                {
                        if ( g->title() == title ) return true;
                }
                return false;
        };

        QVERIFY( !hasGroupNamed( TabId::ContextBarcode, QStringLiteral( "Effects" ) ) );
        QVERIFY( hasGroupNamed( TabId::ContextText, QStringLiteral( "Effects" ) ) );
        QVERIFY( hasGroupNamed( TabId::ContextImage, QStringLiteral( "Effects" ) ) );
        QVERIFY( hasGroupNamed( TabId::ContextShape, QStringLiteral( "Effects" ) ) );
        QVERIFY( hasGroupNamed( TabId::ContextLine, QStringLiteral( "Effects" ) ) );
}


void TestRibbon::mainWindowTabPageSyncAndSelection()
{
        MainWindow win;

        auto* model = new model::Model();
        const auto& templates = model::Db::templates();
        if ( !templates.isEmpty() )
        {
                model->setTmplate( templates.first() );
        }
        win.setModel( model );

        QVERIFY( !win.ribbonBar()->isWelcomeMode() );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Editor ) );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Home );

        // Tab -> page sync
        win.ribbonBar()->setCurrentTab( TabId::Label, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Properties ) );

        // View acts on the label editor, so it shows the editor; Help stays on the current page
        win.ribbonBar()->setCurrentTab( TabId::View, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Editor ) );
        win.ribbonBar()->setCurrentTab( TabId::Help, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Editor ) );
        win.ribbonBar()->setCurrentTab( TabId::Label, true );
        win.ribbonBar()->setCurrentTab( TabId::Help, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Properties ) );

        // Print: the rows-and-print page (the former Data > Fill)
        win.ribbonBar()->setCurrentTab( TabId::Print, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Print ) );
        QCOMPARE( win.pageStack()->currentWidget(), static_cast<QWidget*>( win.fillView() ) );

        auto findActionByShortcut = [&]( const QKeySequence& seq ) -> QAction*
        {
                for ( QAction* a : win.allWindowActions() )
                {
                        if ( a->shortcut() == seq )
                        {
                                return a;
                        }
                }
                return nullptr;
        };
        // Ctrl+3 (old Merge page) is gone; Ctrl+5 stays as an alias of Ctrl+P
        QVERIFY( !findActionByShortcut( QKeySequence( Qt::CTRL | Qt::Key_3 ) ) );
        QAction* fillAct  = findActionByShortcut( QKeySequence( Qt::CTRL | Qt::Key_5 ) );
        QAction* printAct = findActionByShortcut( QKeySequence( QKeySequence::Print ) );
        QVERIFY( fillAct && printAct );
        QVERIFY( fillAct->isEnabled() );

        win.ribbonBar()->setCurrentTab( TabId::Home, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Editor ) );
        printAct->trigger();
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Print ) );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Print );

        win.ribbonBar()->setCurrentTab( TabId::Home, true );
        fillAct->trigger();
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Print ) );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Print );

        // The Print tab keeps Rows, Live data, Output; import and export are elsewhere
        auto hasGroup = [&win]( const QString& title ) -> bool
        {
                for ( RibbonGroup* g : win.ribbonBar()->tab( TabId::Print )->groups() )
                {
                        if ( g->title() == title ) return true;
                }
                return false;
        };
        QVERIFY( hasGroup( QStringLiteral( "Rows" ) ) );
        QVERIFY( hasGroup( QStringLiteral( "Live data" ) ) );
        QVERIFY( hasGroup( QStringLiteral( "Output" ) ) );
        QVERIFY( !hasGroup( QStringLiteral( "Import and export" ) ) );
        QVERIFY( !hasGroup( QStringLiteral( "Export" ) ) );
        for ( RibbonButton* b : win.ribbonBar()->tab( TabId::Print )->findChildren<RibbonButton*>() )
        {
                QVERIFY2( b->text() != QStringLiteral( "Send to Zebra" ), "Send to Zebra is gone" );
                QVERIFY2( !b->text().startsWith( QStringLiteral( "Import" ) ), qPrintable( b->text() ) );
                QVERIFY2( !b->text().startsWith( QStringLiteral( "Export" ) ), qPrintable( b->text() ) );
        }

        // Back to Editor and test contextual tab visibility on object selection
        win.ribbonBar()->setCurrentTab( TabId::Home, true );

        auto* textObj = new model::ModelTextObject();
        auto* bcObj   = new model::ModelBarcodeObject();
        model->addObject( textObj );
        model->addObject( bcObj );

        model->unselectAll();
        QVERIFY( !win.ribbonBar()->visibleContextualTab().has_value() );

        model->selectObject( textObj );
        QCOMPARE( win.ribbonBar()->visibleContextualTab(), std::optional<TabId>( TabId::ContextText ) );
        // Single selection does not steal focus from Home
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Home );

        // User switches to Text contextual tab, then selects Barcode -> follows to ContextBarcode
        win.ribbonBar()->setCurrentTab( TabId::ContextText, true );
        model->unselectAll();
        model->selectObject( bcObj );
        QCOMPARE( win.ribbonBar()->visibleContextualTab(), std::optional<TabId>( TabId::ContextBarcode ) );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::ContextBarcode );

        // Selecting both hides contextual tab and returns to Home
        model->selectAll();
        QVERIFY( !win.ribbonBar()->visibleContextualTab().has_value() );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Home );

        // Collapse ribbon toggle
        QVERIFY( !win.ribbonBar()->isCollapsed() );
        win.ribbonBar()->toggleCollapsed();
        QVERIFY( win.ribbonBar()->isCollapsed() );
        win.ribbonBar()->toggleCollapsed();
        QVERIFY( !win.ribbonBar()->isCollapsed() );
}


void TestRibbon::fillViewRibbonHostedVsStandalone()
{
        // Default standalone mode for glabels-fill kiosk keeps inline toolbar & output buttons
        FillView standalone;
        QVERIFY( !standalone.isRibbonHosted() );
        QVERIFY( !standalone.addRowButton->isHidden() );
        QVERIFY( !standalone.printButton->isHidden() );
        QVERIFY( !standalone.systemDialogButton->isHidden() );
        // The legacy "Send to Zebra" button is gone (Print still routes Zebra printers to ZPL)
        QVERIFY( !standalone.findChild<QWidget*>( QStringLiteral( "zplButton" ) ) );

        // Ribbon-hosted mode hides redundant inline toolbar & output buttons
        standalone.setRibbonHosted( true );
        QVERIFY( standalone.isRibbonHosted() );
        QVERIFY( standalone.addRowButton->isHidden() );
        QVERIFY( standalone.printButton->isHidden() );
        QVERIFY( standalone.systemDialogButton->isHidden() );

        // Color decorator friendly names
        QCOMPARE( friendlyColorName( QColor( 0, 0, 0 ) ), QStringLiteral( "Black" ) );
        QCOMPARE( friendlyColorName( QColor( 255, 255, 255 ) ), QStringLiteral( "White" ) );
        QCOMPARE( friendlyColorName( QColor( 0x4F, 0x46, 0xE5 ) ), QStringLiteral( "Indigo" ) );
        QCOMPARE( friendlyColorName( QColor( 0, 0, 0, 0 ), QStringLiteral( "No fill" ) ), QStringLiteral( "No fill" ) );

        // Page visual-review invariants: sentence case, Variables intro caption, workWell preview cards
        PropertiesView propsView;
        QCOMPARE( propsView.similarProductsGroupBox->title(), QStringLiteral( "Similar products" ) );
        QCOMPARE( propsView.parametersGroupBox->title(), QStringLiteral( "Adjustable parameters" ) );
        QVERIFY( !propsView.findChildren<QFrame*>().isEmpty() );

        VariablesView varsView;
        bool foundVarsIntro = false;
        for ( QLabel* lbl : varsView.findChildren<QLabel*>() )
        {
                if ( lbl->text().contains( QStringLiteral( "${name}" ) ) )
                {
                        foundVarsIntro = true;
                        break;
                }
        }
        QVERIFY( foundVarsIntro );

        PrintView printView;
        bool foundPrintWorkWell = false;
        for ( QFrame* f : printView.findChildren<QFrame*>() )
        {
                if ( f->property( "role" ).toString() == QStringLiteral( "workWell" ) )
                {
                        foundPrintWorkWell = true;
                        break;
                }
        }
        QVERIFY( foundPrintWorkWell );
}


void TestRibbon::deployTabFollowsPreference()
{
        const bool before = model::Settings::enableDeploy();
        model::Settings::setEnableDeploy( false );

        MainWindow win;
        auto* model = new model::Model();
        const auto& templates = model::Db::templates();
        if ( !templates.isEmpty() )
        {
                model->setTmplate( templates.first() );
        }
        win.setModel( model );

        // Off by default: no Deploy tab, and it cannot be selected
        QVERIFY( !model::Settings::enableDeploy() );
        QVERIFY( win.ribbonBar()->isTabHidden( TabId::Deploy ) );
        win.ribbonBar()->setCurrentTab( TabId::Deploy, true );
        QVERIFY( win.ribbonBar()->currentTab() != TabId::Deploy );
        QVERIFY( win.pageStack()->currentIndex() != static_cast<int>( PageId::Deploy ) );

        // The ribbon mechanism: a shown tab can be selected; hiding the current tab goes Home
        {
                RibbonBar bar;
                bar.addTab( TabId::Home, QStringLiteral( "Home" ) );
                bar.addTab( TabId::Deploy, QStringLiteral( "Deploy" ) );
                bar.setWelcomeMode( false );
                bar.setTabHidden( TabId::Deploy, true );
                bar.setCurrentTab( TabId::Deploy );
                QCOMPARE( bar.currentTab(), TabId::Home );
                bar.setTabHidden( TabId::Deploy, false );
                bar.setCurrentTab( TabId::Deploy );
                QCOMPARE( bar.currentTab(), TabId::Deploy );
                bar.setTabHidden( TabId::Deploy, true );
                QCOMPARE( bar.currentTab(), TabId::Home );
        }

        if ( !model::Settings::instance()->isWritable() )
        {
                QSKIP( "Settings cannot be written here (sandboxed registry); runtime toggle not testable." );
        }

        // Turned on: the tab appears at once and opens the Deploy page
        model::Settings::setEnableDeploy( true );
        QVERIFY( !win.ribbonBar()->isTabHidden( TabId::Deploy ) );
        win.ribbonBar()->setCurrentTab( TabId::Deploy, true );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Deploy ) );

        // Turned off while on it: back to the label
        model::Settings::setEnableDeploy( false );
        QVERIFY( win.ribbonBar()->isTabHidden( TabId::Deploy ) );
        QCOMPARE( win.pageStack()->currentIndex(), static_cast<int>( PageId::Editor ) );
        QCOMPARE( win.ribbonBar()->currentTab(), TabId::Home );

        model::Settings::setEnableDeploy( before );
}


void TestRibbon::variablesDialogFromLabelTab()
{
        MainWindow win;
        auto* model = new model::Model();
        const auto& templates = model::Db::templates();
        if ( !templates.isEmpty() )
        {
                model->setTmplate( templates.first() );
        }
        win.setModel( model );

        // The Label tab has a Variables... button bound to the Ctrl+4 action
        QAction* varsAct = nullptr;
        for ( QAction* a : win.allWindowActions() )
        {
                if ( a->shortcut() == QKeySequence( Qt::CTRL | Qt::Key_4 ) )
                {
                        varsAct = a;
                }
        }
        QVERIFY( varsAct );
        QVERIFY( varsAct->isEnabled() );
        bool onLabelTab = false;
        for ( RibbonButton* b : win.ribbonBar()->tab( TabId::Label )->findChildren<RibbonButton*>() )
        {
                if ( b->action() == varsAct ) onLabelTab = true;
        }
        QVERIFY( onLabelTab );

        // It opens a modal dialog holding the variables table and its Add / Edit / Delete buttons;
        // the page stays where it was (there is no Variables page any more)
        const int pageBefore = win.pageStack()->currentIndex();
        QDialog* dialog = win.variablesDialog();
        QVERIFY( dialog );
        bool sawDialog = false;
        QTimer::singleShot( 0, [&]()
        {
                sawDialog = dialog->isVisible() && dialog->isModal();
                auto* view = dialog->findChild<VariablesView*>();
                sawDialog = sawDialog && view && view->isVisible() && view->addButton->isVisible()
                            && view->editButton->isVisible() && view->deleteButton->isVisible();
                QTest::keyClick( dialog, Qt::Key_Escape );   // Esc closes it
        } );
        varsAct->trigger();
        QVERIFY( sawDialog );
        QVERIFY( !dialog->isVisible() );
        QCOMPARE( win.pageStack()->currentIndex(), pageBefore );
}


QTEST_MAIN( TestRibbon )
