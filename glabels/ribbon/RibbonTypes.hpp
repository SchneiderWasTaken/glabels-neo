//  RibbonTypes.hpp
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

#ifndef ribbon_RibbonTypes_hpp
#define ribbon_RibbonTypes_hpp


#include <QAction>
#include <QString>

#include <optional>


namespace glabels::ribbon
{

        ///
        /// Ribbon tab identifiers
        ///
        enum class TabId
        {
                Home,
                Label,
                Print,
                Deploy,
                View,
                Help,
                ContextText,
                ContextBarcode,
                ContextImage,
                ContextShape,
                ContextLine
        };


        ///
        /// Stacked page identifiers matching MainWindow::mPages.
        /// Print is the rows-and-print page (FillView, formerly Data > Fill), with every option
        /// of the old Print page.  There is no Merge, Variables or legacy Print page any more:
        /// variables are edited in a dialog (Label tab, Content panel).
        ///
        enum class PageId
        {
                Welcome    = 0,
                Editor     = 1,
                Properties = 2,
                Print      = 3,
                Deploy     = 4
        };


        ///
        /// Current editor selection classification
        ///
        enum class SelectionKind
        {
                None,
                Multiple,
                Text,
                Barcode,
                Image,
                Box,
                Ellipse,
                Line
        };


        ///
        /// True when tab is one of the five contextual object tabs
        ///
        bool isContextualTab( TabId tab );


        ///
        /// Return the contextual tab for a single selected object, or nullopt for None/Multiple
        ///
        std::optional<TabId> contextualTabForSelection( SelectionKind kind );


        ///
        /// Return the page to show for a given ribbon tab.
        /// View and Help return nullopt (stay on the current page).
        ///
        std::optional<PageId> pageForTab( TabId tab );


        ///
        /// Return the ribbon tab that owns a given page.
        ///
        TabId tabForPage( PageId page );


        ///
        /// True if contextual tab should be shown given the current page and selection.
        /// Per SPEC 5.3: on Label, Print, Deploy tabs no contextual tab is shown.
        ///
        bool shouldShowContextualTab( PageId currentPage, SelectionKind kind );


        ///
        /// Resolve the active tab after a selection change.
        ///
        /// - Single object + activateRequested (after creation or double-click) -> contextual tab.
        /// - Already on a contextual tab + selection becomes empty/multiple -> Home.
        /// - Already on a contextual tab + selection changes to another single type -> new contextual tab.
        /// - Otherwise keep currentTab unchanged (single click does not steal focus).
        ///
        TabId resolveTabOnSelectionChange( TabId         currentTab,
                                           PageId        currentPage,
                                           SelectionKind selection,
                                           bool          activateRequested );


        ///
        /// Strip Qt keyboard accelerator ampersands ("&Save As..." -> "Save As...", "A&&B" -> "A&B")
        ///
        QString stripMnemonic( const QString& text );


        ///
        /// Format a rich-text ribbon tooltip (SPEC 5.2, D10):
        /// bold title (without &), shortcut in parentheses, status tip underneath.
        ///
        QString formatActionTooltip( const QAction* action );

}


#endif // ribbon_RibbonTypes_hpp
