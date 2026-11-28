//  ContentPanel.hpp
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

#ifndef ribbon_ContentPanel_hpp
#define ribbon_ContentPanel_hpp


#include "RibbonTypes.hpp"

#include "model/ExternalDataSource.hpp"
#include "model/Model.hpp"

#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRect>
#include <QStackedWidget>
#include <QWidget>

class QCheckBox;
class QEvent;
class QVBoxLayout;
class QScrollArea;
class QTabBar;
class QTimer;
class QToolButton;


namespace glabels::ribbon
{

        class RibbonDropButton;

        ///
        /// Layout of one column card in the Content panel's Data tab: where the column
        /// name, the sample value and the status ("On label", "Not on label",
        /// "Fills ${price}", "Quantity"...) are drawn at a given card width.
        ///
        /// A pure function of the inputs, so unit tests can pin the anti-clipping rules:
        /// the status keeps its full text when it fits, moves to a small pill on the
        /// sample line when the top line is tight, and is only ever elided with an
        /// ellipsis -- never cut mid-word.  Long names elide.
        ///
        struct ColumnCardLayout
        {
                bool    statusOnSecondLine{ false };   // status moved to a pill under the name
                bool    drawPill{ false };             // paint a rounded pill behind the status
                QRect   nameRect;
                QString nameText;                      // the full name, or ends with an ellipsis
                QRect   sampleRect;
                QString sampleText;                   // the sample, or ends with an ellipsis
                QRect   statusRect;
                QString statusText;                    // the full status, or ends with an ellipsis
        };

        ///
        /// Compute the card layout for a card `width` device-independent pixels wide.
        /// When name and status cannot share the top line, the status becomes a small
        /// pill on the sample line instead of being truncated.
        ///
        ColumnCardLayout layoutColumnCard( int            width,
                                           const QString& name,
                                           const QString& sample,
                                           const QString& useText,
                                           const QFont&   nameFont,
                                           const QFont&   statusFont,
                                           const QFont&   sampleFont );

        ///
        /// Right-hand 300px Content panel (SPEC 6.5).
        /// Hosts the transplanted content controls from ObjectEditor (textEdit, barcodeDataEdit,
        /// image file controls) plus the live Merge Fields and Variables chip lists.
        ///
        class ContentPanel : public QWidget
        {
                Q_OBJECT

        public:
                struct TransplantedControls
                {
                        QWidget*     textEdit{ nullptr };
                        QWidget*     textInsertFieldButton{ nullptr };
                        QWidget*     barcodeDataEdit{ nullptr };
                        QWidget*     barcodeInsertFieldButton{ nullptr };
                        QLineEdit*   imageFilenameSource{ nullptr }; // synced with ContentPanel's display
                        QPushButton* imageBrowseSource{ nullptr };
                        QWidget*     imageFieldButton{ nullptr };
                };

        public:
                explicit ContentPanel( QWidget* parent = nullptr );

                /// Transplant ObjectEditor's content widgets once at startup (SPEC 3.4).
                void installControls( const TransplantedControls& controls );

                /// Bind to the active model so Fields and Variables stay up to date.
                void setModel( model::Model* model );

                /// Switch visible editor section based on current selection.
                void setSelectionKind( SelectionKind kind );

                /// Source name and sync status from the Fill view (Data section header).
                void setSourceStatus( const QString& title, const QString& status, bool isError, bool isBusy );

                /// Show the Data tab (columns, mapping) instead of the Object tab.
                void revealDataSection();

                /// MIME type of a dragged data column (payload: the column name, UTF-8).
                static QString columnMimeType();

                /// Passed to columnChosen() when the person picks "Leave blank".
                static QString blankColumnToken();

                /// Passed to columnChosen() when the person resets a field to automatic matching.
                static QString resetColumnToken();

        signals:
                /// Emitted when user double-clicks a field or variable chip row.
                void fieldActivated( const QString& key );

                /// Connect (or change) the data source.
                void connectSourceRequested( glabels::model::ExternalSourceKind kind );

                /// Refresh the linked data source.
                void refreshSourceRequested();

                /// The person chose the column that fills a label field (blankColumnToken() = leave blank).
                void columnChosen( const QString& field, const QString& column );

                /// Put a column on the label as a new text object (right-click menu).
                void columnAddRequested( const QString& field );

                /// Bring rows in from a CSV (false) or Excel (true) file.
                void importFileRequested( bool excel );

                /// Unlink the data source.
                void disconnectSourceRequested();

                /// Open the Variables page (Data > Variables) to add or edit variables.
                void manageVariablesRequested();

                /// Go to the Fill page: choose rows, set quantities, print.
                void rowsAndPrintRequested();

                /// "Show row data on the label" toggled.
                void showRowDataToggled( bool on );

                /// Which Fill row the editor shows.
                void previewRowChanged( int row );

        protected:
                void paintEvent( QPaintEvent* event ) override;
                bool eventFilter( QObject* watched, QEvent* event ) override;

        private slots:
                void refreshFieldsAndVariables();
                void onThemeChanged();
                void scheduleDataRefresh();
                void rebuildDataSection();

        private:
                void syncFieldButtons();
                void buildDataSection( QWidget* parent, QVBoxLayout* into );
                void stepPreviewRow( int delta );
                void showTab( int index );
                void updateTabBadge( int nNeedingColumn );
                void updateRowNav();
                void fitScrollBody();

                model::Model*   mModel{ nullptr };
                SelectionKind   mSelectionKind{ SelectionKind::None };

                QLabel*         mTypeCaption{ nullptr };
                QStackedWidget* mEditorStack{ nullptr };

                QWidget*        mTextPage{ nullptr };
                QWidget*        mBarcodePage{ nullptr };
                QWidget*        mImagePage{ nullptr };
                QLineEdit*      mImageFileMirror{ nullptr };

                QPushButton*      mTextFieldSource{ nullptr };
                QPushButton*      mBarcodeFieldSource{ nullptr };
                QPushButton*      mImageFieldSource{ nullptr };
                RibbonDropButton* mTextFieldBtn{ nullptr };
                RibbonDropButton* mBarcodeFieldBtn{ nullptr };
                RibbonDropButton* mImageFieldBtn{ nullptr };

                QWidget*        mFieldsSection{ nullptr };
                QLabel*         mFieldsSourceLabel{ nullptr };
                QWidget*        mFieldsListHost{ nullptr };

                QWidget*        mVariablesSection{ nullptr };
                QWidget*        mVariablesListHost{ nullptr };

                // Data section: the linked source, its columns, and the fields that still need one
                QScrollArea*    mScroll{ nullptr };
                QTabBar*        mTabBar{ nullptr };
                QWidget*        mObjectTab{ nullptr };
                bool            mHadSource{ false };
                bool            mAutoRowPreviewDone{ false };
                QWidget*        mDataSection{ nullptr };
                QLabel*         mDataCaption{ nullptr };
                QWidget*        mDataEmptyBox{ nullptr };
                QWidget*        mDataSourceBox{ nullptr };
                QLabel*         mDataTitleLabel{ nullptr };
                QLabel*         mDataStatusLabel{ nullptr };
                QPushButton*    mDataRefreshBtn{ nullptr };
                QPushButton*    mDataChangeBtn{ nullptr };
                QPushButton*    mDataDisconnectBtn{ nullptr };
                QWidget*        mRowNavBox{ nullptr };
                QCheckBox*      mShowRowCheck{ nullptr };
                QToolButton*    mRowPrevBtn{ nullptr };
                QToolButton*    mRowNextBtn{ nullptr };
                QLabel*         mRowLabel{ nullptr };
                QLabel*         mColumnsHeader{ nullptr };
                QWidget*        mColumnsHost{ nullptr };
                QLabel*         mNeedsHeader{ nullptr };
                QWidget*        mNeedsHost{ nullptr };
                QToolButton*    mMappedToggle{ nullptr };
                QWidget*        mMappedHost{ nullptr };
                bool            mMappedOpen{ false };
                QPushButton*    mRowsPrintBtn{ nullptr };
                QTimer*         mDataTimer{ nullptr };

                QString         mSourceTitle;
                QString         mSourceStatus;
                bool            mSourceError{ false };
                bool            mSourceBusy{ false };
                QString         mDataSignature;
                int             mPreviewRow{ 0 };
        };

}


#endif // ribbon_ContentPanel_hpp
