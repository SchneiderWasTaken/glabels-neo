//  FillView.cpp
//
//  Copyright (C) 2014-2026  Jaye Evins <evins@snaught.com>
//  Copyright (C) 2026       gLabels Neo contributors
//
//  This file is part of gLabels-qt.
//
//  gLabels-qt is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  gLabels-qt is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with gLabels-qt.  If not, see <http://www.gnu.org/licenses/>.
//


#include "FillView.hpp"

#include "PrintHistoryDialog.hpp"
#include "PrinterMonitor.hpp"
#include "ZplRenderer.hpp"

#include "datasource/ExternalDataSourceDialog.hpp"
#include "datasource/SecretStore.hpp"

#include "model/ColumnMatcher.hpp"
#include "model/FieldBinding.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/Model.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"

#include "merge/Factory.hpp"

#include <QDebug>
#include <memory>
#include <QCheckBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLayout>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QCryptographicHash>
#include <QMessageBox>
#include <QPrinter>
#include <QPrinterInfo>
#include <QPrintDialog>
#include <QProgressDialog>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidgetItem>
#include <QTextStream>
#include <QToolButton>

#ifndef GLABELS_FILL_NO_XLSX
#include <xlsxdocument.h>
#endif


namespace
{
        const QRegularExpression fieldTokenRegex( QStringLiteral(R"(\$\{([^}:]+)[}:])") );

        // Minimal RFC-4180 delimited line parser (comma for CSV, tab for TSV).
        QStringList parseCsvLine( const QString& line, QChar delimiter = QLatin1Char( ',' ) )
        {
                QStringList fields;
                QString cur;
                bool inQuotes = false;
                for ( int i = 0; i < line.size(); ++i )
                {
                        QChar c = line.at( i );
                        if ( inQuotes )
                        {
                                if ( c == '"' )
                                {
                                        if ( i + 1 < line.size() && line.at( i + 1 ) == '"' )
                                        {
                                                cur.append( '"' );
                                                ++i;
                                        }
                                        else
                                        {
                                                inQuotes = false;
                                        }
                                }
                                else
                                {
                                        cur.append( c );
                                }
                        }
                        else
                        {
                                if ( c == '"' )
                                {
                                        inQuotes = true;
                                }
                                else if ( c == delimiter )
                                {
                                        fields.append( cur );
                                        cur.clear();
                                }
                                else
                                {
                                        cur.append( c );
                                }
                        }
                }
                fields.append( cur );
                return fields;
        }

        QString csvQuote( const QString& s )
        {
                if ( s.contains( ',' ) || s.contains( '"' ) || s.contains( '\n' ) || s.contains( '\r' ) )
                {
                        QString out = s;
                        out.replace( '"', "\"\"" );
                        return "\"" + out + "\"";
                }
                return s;
        }
}


namespace glabels
{


        ///
        /// Constructor
        ///
        FillView::FillView( QWidget *parent )
                : QWidget(parent)
        {
                setupUi( this );

                titleLabel->setText( tr("Fill") );
                startPositionSpin->setToolTip( tr( "The first label on the sheet to print on. It moves past the labels just printed on a sheet printer; "
                                                  "set it back to 1 for a fresh sheet. PDF files and virtual printers do not move it." ) );
                titleLabel->setProperty( "role", QStringLiteral( "pageTitle" ) );
                productLabel->setProperty( "role", QStringLiteral( "caption" ) );
                productLabel->setWordWrap( false );
                printDescriptionLabel->setProperty( "role", QStringLiteral( "caption" ) );
                printDescriptionLabel->setAlignment( Qt::AlignLeft | Qt::AlignVCenter );
                addRowButton->setText( tr("Add row") );

                // Compact icons on destination combo & standalone print button
                destinationCombo->setIconSize( QSize( 16, 16 ) );
                destinationCombo->setMinimumWidth( 220 );
                printButton->setIconSize( QSize( 16, 16 ) );
                printButton->setStyleSheet( QString() );

                // Rebuild FillView layout to match s12 mockup (works cleanly in both ribbon-hosted
                // and standalone kiosk modes, keeping every .ui widget and connection intact).
                line->hide();
                rootLayout->removeItem( leftLayout );
                rootLayout->removeWidget( line );
                rootLayout->removeItem( previewLayout );
                rootLayout->setContentsMargins( 24, 18, 24, 18 );
                rootLayout->setSpacing( 0 );

                leftLayout->removeWidget( titleLabel );
                leftLayout->removeWidget( productLabel );
                leftLayout->removeItem( toolbarLayout );
                leftLayout->removeItem( viewModeLayout );
                leftLayout->removeWidget( jobsTable );
                leftLayout->removeItem( destinationLayout );
                leftLayout->removeItem( startLayout );
                leftLayout->removeWidget( printButton );
                leftLayout->removeWidget( printDescriptionLabel );
                leftLayout->removeWidget( systemDialogButton );
                previewLayout->removeWidget( preview );
                previewLayout->removeItem( pageNavLayout );

                auto* mainCol = new QVBoxLayout();
                mainCol->setContentsMargins( 0, 0, 0, 0 );
                mainCol->setSpacing( 12 );

                // Header row: "Fill" + product summary on left, "Preview:" + combo on right (s12)
                auto* headerRow = new QHBoxLayout();
                headerRow->setSpacing( 12 );
                headerRow->addWidget( titleLabel, 0, Qt::AlignVCenter );
                headerRow->addWidget( productLabel, 0, Qt::AlignVCenter );
                headerRow->addStretch( 1 );
                headerRow->addWidget( viewModeLabel, 0, Qt::AlignVCenter );
                headerRow->addWidget( viewModeCombo, 0, Qt::AlignVCenter );
                mainCol->addLayout( headerRow );

                // Inline toolbar row (only visible in standalone glabels-fill kiosk mode)
                linkGoogleSheetsButton = new QToolButton( this );
                linkGoogleSheetsButton->setText( tr("Google Sheets...") );
                linkGoogleSheetsButton->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
                linkExternalSourceButton = new QToolButton( this );
                linkExternalSourceButton->setText( tr("Redash...") );
                linkExternalSourceButton->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
                refreshExternalSourceButton = new QToolButton( this );
                refreshExternalSourceButton->setText( tr("Refresh") );
                refreshExternalSourceButton->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
                refreshExternalSourceButton->setEnabled( false );
                const int spacerIdx = toolbarLayout->indexOf( toolbarSpacer );
                const int insertAt = ( spacerIdx >= 0 ) ? spacerIdx : toolbarLayout->count();
                toolbarLayout->insertWidget( insertAt, linkGoogleSheetsButton );
                toolbarLayout->insertWidget( insertAt + 1, linkExternalSourceButton );
                toolbarLayout->insertWidget( insertAt + 2, refreshExternalSourceButton );
                connect( linkGoogleSheetsButton, &QToolButton::clicked,
                         this, &FillView::onLinkGoogleSheetsClicked );
                connect( linkExternalSourceButton, &QToolButton::clicked,
                         this, &FillView::onLinkExternalSourceClicked );
                connect( refreshExternalSourceButton, &QToolButton::clicked,
                         this, &FillView::onRefreshExternalSourceClicked );
                mainCol->addLayout( toolbarLayout );

                // Linked external data source banner (hidden unless a live source is attached)
                mExternalBanner = new QFrame( this );
                mExternalBanner->setProperty( "role", QStringLiteral( "card" ) );
                mExternalBanner->setFrameShape( QFrame::StyledPanel );
                auto* bannerLayout = new QHBoxLayout( mExternalBanner );
                bannerLayout->setContentsMargins( 12, 8, 12, 8 );
                bannerLayout->setSpacing( 10 );

                auto* bannerTextCol = new QVBoxLayout();
                bannerTextCol->setContentsMargins( 0, 0, 0, 0 );
                bannerTextCol->setSpacing( 2 );
                mExternalTitleLabel = new QLabel( mExternalBanner );
                mExternalTitleLabel->setStyleSheet( QStringLiteral( "font-weight: 600;" ) );
                mExternalStatusLabel = new QLabel( mExternalBanner );
                mExternalStatusLabel->setProperty( "role", QStringLiteral( "caption" ) );
                bannerTextCol->addWidget( mExternalTitleLabel );
                bannerTextCol->addWidget( mExternalStatusLabel );
                bannerLayout->addLayout( bannerTextCol, 1 );

                mBannerRefreshBtn = new QPushButton( tr("Refresh"), mExternalBanner );
                mBannerConfigureBtn = new QPushButton( tr("Settings..."), mExternalBanner );
                mBannerUnlinkBtn = new QPushButton( tr("Disconnect"), mExternalBanner );
                bannerLayout->addWidget( mBannerRefreshBtn );
                bannerLayout->addWidget( mBannerConfigureBtn );
                bannerLayout->addWidget( mBannerUnlinkBtn );
                mExternalBanner->hide();
                mainCol->addWidget( mExternalBanner );

                // Strip shown when the linked source has columns but some label fields have none.
                // The choice itself is made in the Data panel of the Home tab, next to the label.
                mUnmappedStrip = new QFrame( this );
                mUnmappedStrip->setProperty( "role", QStringLiteral( "card" ) );
                mUnmappedStrip->setFrameShape( QFrame::StyledPanel );
                auto* stripLayout = new QHBoxLayout( mUnmappedStrip );
                stripLayout->setContentsMargins( 12, 8, 12, 8 );
                stripLayout->setSpacing( 10 );
                mUnmappedLabel = new QLabel( mUnmappedStrip );
                mUnmappedLabel->setWordWrap( true );
                mUnmappedBtn = new QPushButton( tr("Map on Home..."), mUnmappedStrip );
                stripLayout->addWidget( mUnmappedLabel, 1 );
                stripLayout->addWidget( mUnmappedBtn );
                mUnmappedStrip->hide();
                mainCol->addWidget( mUnmappedStrip );
                connect( mUnmappedBtn, &QPushButton::clicked, this, &FillView::mapColumnsRequested );

                connect( mBannerRefreshBtn, &QPushButton::clicked,
                         this, &FillView::onRefreshExternalSourceClicked );
                connect( mBannerConfigureBtn, &QPushButton::clicked, this, [this]()
                {
                        if ( mModel && mModel->externalDataSource().kind == model::ExternalSourceKind::File )
                        {
                                chooseFileSource();
                        }
                        else
                        {
                                const auto kind = mModel ? mModel->externalDataSource().kind
                                                         : model::ExternalSourceKind::Redash;
                                openExternalSourceDialog( kind );
                        }
                } );
                connect( mBannerUnlinkBtn, &QPushButton::clicked,
                         this, &FillView::onUnlinkExternalSourceClicked );

                connect( &mRedashClient, &datasource::ExternalDataFetcher::started,
                         this, &FillView::onExternalFetchStarted );
                connect( &mRedashClient, &datasource::ExternalDataFetcher::progressChanged,
                         this, &FillView::onExternalFetchProgress );
                connect( &mRedashClient, &datasource::ExternalDataFetcher::finished,
                         this, &FillView::onExternalFetchFinished );
                connect( &mRedashClient, &datasource::ExternalDataFetcher::failed,
                         this, &FillView::onExternalFetchFailed );

                connect( &mGoogleSheetsClient, &datasource::ExternalDataFetcher::started,
                         this, &FillView::onExternalFetchStarted );
                connect( &mGoogleSheetsClient, &datasource::ExternalDataFetcher::progressChanged,
                         this, &FillView::onExternalFetchProgress );
                connect( &mGoogleSheetsClient, &datasource::ExternalDataFetcher::finished,
                         this, &FillView::onExternalFetchFinished );
                connect( &mGoogleSheetsClient, &datasource::ExternalDataFetcher::failed,
                         this, &FillView::onExternalFetchFailed );

                // Row filter: a small search box above the jobs table.  It hides rows
                // whose cells do not contain the text (case-insensitive, any column);
                // it never changes which rows are checked or printed.
                mFilterEdit = new QLineEdit( this );
                mFilterEdit->setPlaceholderText( tr( "Filter rows" ) );
                mFilterEdit->setAccessibleName( tr( "Filter rows" ) );
                mFilterClearButton = new QToolButton( this );
                mFilterClearButton->setText( tr( "Clear" ) );
                mFilterClearButton->setToolButtonStyle( Qt::ToolButtonTextOnly );
                mFilterClearButton->setEnabled( false );
                mFilterCountLabel = new QLabel( this );
                mFilterCountLabel->setProperty( "role", QStringLiteral( "caption" ) );
                mFilterCountLabel->hide();
                auto* filterRow = new QHBoxLayout();
                filterRow->setSpacing( 6 );
                filterRow->addWidget( mFilterEdit, 1 );
                filterRow->addWidget( mFilterClearButton, 0 );
                filterRow->addWidget( mFilterCountLabel, 0 );

                // Middle row: jobs table on left, Sheet preview card on workWell on right (s12)
                auto* middleRow = new QHBoxLayout();
                middleRow->setSpacing( 16 );
                mMiddleRow = middleRow;
                mRowsPane = new QWidget( this );
                auto* tableCol = new QVBoxLayout( mRowsPane );
                tableCol->setContentsMargins( 0, 0, 0, 0 );
                tableCol->setSpacing( 6 );
                tableCol->addLayout( filterRow );
                tableCol->addWidget( jobsTable, 1 );
                middleRow->addWidget( mRowsPane, 1 );

                auto* previewCard = new QGroupBox( tr("Sheet preview"), this );
                mPreviewCard = previewCard;
                previewCard->setProperty( "role", QStringLiteral( "card" ) );
                previewCard->setFixedWidth( 360 );
                auto* cardLayout = new QVBoxLayout( previewCard );
                cardLayout->setContentsMargins( 0, 0, 0, 0 );
                cardLayout->setSpacing( 0 );

                // Preview header: "Expand preview" shows the whole sheet as large as the page
                // allows; the same button reads "Back to rows" while expanded (Esc too).
                auto* previewHeader = new QHBoxLayout();
                previewHeader->setContentsMargins( 12, 4, 8, 4 );
                previewHeader->addStretch( 1 );
                expandPreviewButton = new QToolButton( previewCard );
                expandPreviewButton->setObjectName( QStringLiteral( "expandPreviewButton" ) );
                expandPreviewButton->setToolButtonStyle( Qt::ToolButtonTextOnly );
                expandPreviewButton->setFocusPolicy( Qt::StrongFocus );
                fullScreenPreviewButton = new QToolButton( previewCard );
                fullScreenPreviewButton->setObjectName( QStringLiteral( "fullScreenPreviewButton" ) );
                fullScreenPreviewButton->setText( tr( "Full screen" ) );
                fullScreenPreviewButton->setToolTip( tr( "Show the sheet exactly as it will print, as large as the screen allows" ) );
                fullScreenPreviewButton->setToolButtonStyle( Qt::ToolButtonTextOnly );
                fullScreenPreviewButton->setFocusPolicy( Qt::StrongFocus );
                previewHeader->addWidget( fullScreenPreviewButton, 0 );
                connect( fullScreenPreviewButton, &QToolButton::clicked, this, &FillView::showFullScreenPreview );
                previewHeader->addWidget( expandPreviewButton, 0 );
                cardLayout->addLayout( previewHeader );
                connect( expandPreviewButton, &QToolButton::clicked,
                         this, [this]() { setPreviewExpanded( !mPreviewExpanded ); } );

                auto* well = new QFrame( previewCard );
                well->setProperty( "role", QStringLiteral( "workWell" ) );
                well->setAttribute( Qt::WA_StyledBackground, true );
                auto* wellLayout = new QVBoxLayout( well );
                wellLayout->setContentsMargins( 16, 16, 16, 12 );
                wellLayout->setSpacing( 8 );
                preview->setParent( well );
                preview->setMinimumSize( 280, 320 );
                preview->setProperty( "role", QStringLiteral( "workWell" ) );
                wellLayout->addWidget( preview, 1 );
                pageNavLayout->setContentsMargins( 0, 0, 0, 4 );
                wellLayout->addLayout( pageNavLayout );
                cardLayout->addWidget( well, 1 );
                middleRow->addWidget( previewCard, 0 );
                mainCol->addLayout( middleRow, 1 );

                // Bottom row: Destination + Start at position + hint (+ standalone print buttons)
                auto* footerRow = new QHBoxLayout();
                footerRow->setSpacing( 10 );
                footerRow->addWidget( destinationLabel, 0, Qt::AlignVCenter );
                footerRow->addWidget( destinationCombo, 0, Qt::AlignVCenter );
                footerRow->addSpacing( 6 );
                footerRow->addWidget( startPositionLabel, 0, Qt::AlignVCenter );
                footerRow->addWidget( startPositionSpin, 0, Qt::AlignVCenter );

                // Print-time serial-counter continuation, next to "Start at position".
                // Kept as runtime-only start values: the label's own initial values are
                // never modified and nothing extra is saved in the .glabels file.
                continueNumberingCheck = new QCheckBox( tr("Continue numbering from the last job"), this );
                continueNumberingCheck->setChecked( false );
                continueNumberingCheck->hide();
                nextValuesLabel = new QLabel( this );
                nextValuesLabel->setProperty( "role", QStringLiteral( "caption" ) );
                nextValuesLabel->hide();
                resetNumberingButton = new QPushButton( tr("Reset numbering"), this );
                resetNumberingButton->hide();
                footerRow->addWidget( continueNumberingCheck, 0, Qt::AlignVCenter );
                footerRow->addWidget( nextValuesLabel, 0, Qt::AlignVCenter );
                footerRow->addWidget( resetNumberingButton, 0, Qt::AlignVCenter );
                connect( continueNumberingCheck, &QCheckBox::toggled,
                         this, &FillView::onContinueNumberingToggled );
                connect( resetNumberingButton, &QPushButton::clicked,
                         this, &FillView::onResetNumberingClicked );

                footerRow->addSpacing( 8 );
                footerRow->addWidget( printDescriptionLabel, 1, Qt::AlignVCenter );
                footerRow->addWidget( printButton, 0, Qt::AlignVCenter );
                footerRow->addWidget( systemDialogButton, 0, Qt::AlignVCenter );
                printHistoryButton = new QPushButton( tr( "Print history..." ), this );
                footerRow->addWidget( printHistoryButton, 0, Qt::AlignVCenter );

                pagePrintButton = new QPushButton( tr( "Print" ), this );
                pagePrintButton->setObjectName( QStringLiteral( "pagePrintButton" ) );
                pagePrintButton->setProperty( "role", QStringLiteral( "primary" ) );
                pagePrintButton->setMinimumWidth( 150 );
                pagePrintButton->setVisible( false );   // shown when the ribbon hosts the page
                footerRow->addWidget( pagePrintButton, 0, Qt::AlignVCenter );
                connect( pagePrintButton, &QPushButton::clicked, this, [this]() { onPrintButtonClicked(); } );
                mainCol->addLayout( footerRow );

                // Second footer row: the print options of the old Print page
                mainCol->addWidget( createPrintOptionsRow() );
                setPreviewExpanded( false );   // sets the button text and tooltip

                connect( printHistoryButton, &QPushButton::clicked, this, &FillView::onPrintHistoryClicked );

                rootLayout->addLayout( mainCol, 1 );

                jobsTable->setModel( &mJobsModel );
                jobsTable->horizontalHeader()->setStretchLastSection( true );
                // Headers sit over their data (the last column stretches, and a centred title would float away)
                jobsTable->horizontalHeader()->setDefaultAlignment( Qt::AlignLeft | Qt::AlignVCenter );
                jobsTable->setColumnWidth( FillJobModel::QUANTITY_COLUMN, 64 );
                jobsTable->setColumnWidth( FillJobModel::PRINT_COLUMN, 70 );
                jobsTable->setSelectionBehavior( QAbstractItemView::SelectRows );

                viewModeCombo->setCurrentIndex( 1 ); // "Checked rows" by default

                auto* printerMonitor = PrinterMonitor::instance();
                loadDestinations( printerMonitor->availablePrinters() );
                connect( printerMonitor, SIGNAL(availablePrintersChanged(QStringList)),
                         this, SLOT(onAvailablePrintersChanged(QStringList)) );

                setDestination( model::Settings::recentPrinter() );

                preview->setRenderer( &mRenderer );

                connect( &mJobsModel, SIGNAL(dataChanged(QModelIndex,QModelIndex)),
                         this, SLOT(onJobsDataChanged()) );
                connect( &mJobsModel, SIGNAL(rowsInserted(QModelIndex,int,int)),
                         this, SLOT(onJobsDataChanged()) );
                connect( &mJobsModel, SIGNAL(rowsRemoved(QModelIndex,int,int)),
                         this, SLOT(onJobsDataChanged()) );
                connect( jobsTable->selectionModel(), SIGNAL(selectionChanged(QItemSelection,QItemSelection)),
                         this, SLOT(onSelectionChanged()) );

                // Re-apply the row filter after a model reset (setJobs / clear), so a
                // filtered table never shows stale hidden rows.
                connect( &mJobsModel, &QAbstractItemModel::modelReset,
                         this, [this]() { applyRowFilter(); } );
                connect( mFilterEdit, &QLineEdit::textChanged,
                         this, [this]( const QString& ) { applyRowFilter(); } );
                connect( mFilterClearButton, &QToolButton::clicked,
                         this, [this]() { mFilterEdit->clear(); } );
        }


        ///
        /// Destructor -- restore the model's merge if we still hold it.
        ///
        FillView::~FillView()
        {
                restoreMerge();
        }


        ///
        /// Set Model
        ///
        void FillView::setModel( model::Model* model )
        {
                mLoadedFilePath.clear();
                mReprintHold = false;
                if ( mModel )
                {
                        disconnect( mModel, nullptr, this, nullptr );
                }
                mRedashClient.cancel();
                mGoogleSheetsClient.cancel();
                mLastExternalSyncAt = QDateTime();
                mLastExternalRowCount = 0;
                mLastExternalError.clear();
                mExternalAutoLoaded = false;
                mAppliedColumnMap.clear();
                mBoundFields.clear();

                mModel = model;
                mRenderer.setModel( mModel );

                // A (different) label was loaded: numbering restarts from the label's
                // own initial values.
                mCarryValues.clear();
                applyNumberingOverrides();

                if ( mModel )
                {
                        // MainWindow frees its model before its child widgets: forget it, so closing the
                        // window on this page does not run restoreMerge() against a deleted model
                        connect( mModel, &QObject::destroyed, this, [this]()
                        {
                                mModel = nullptr;
                                mInstalled = false;
                                mSavedMerge = nullptr;
                        } );
                        connect( mModel, SIGNAL(changed()), this, SLOT(onModelChanged()) );
                        connect( mModel, &model::Model::externalDataSourceChanged,
                                 this, &FillView::onExternalSourceChanged );
                        // Counters added, removed or changed: forget carried values that no longer belong
                        connect( mModel, &model::Model::variablesChanged, this, [this]()
                        {
                                QMap<QString,QString> kept;
                                bool anyCounter = false;
                                for ( const auto& v : mModel->constVariables() )
                                {
                                        if ( v.increment() != model::Variable::Increment::NEVER )
                                        {
                                                anyCounter = true;
                                                if ( mCarryValues.contains( v.name() ) )
                                                {
                                                        kept.insert( v.name(), mCarryValues.value( v.name() ) );
                                                }
                                        }
                                }
                                mCarryValues = kept;
                                if ( !anyCounter && continueNumberingCheck && continueNumberingCheck->isChecked() )
                                {
                                        const QSignalBlocker blocker( continueNumberingCheck );
                                        continueNumberingCheck->setChecked( false );
                                }
                                applyNumberingOverrides();
                        } );
                }

                onModelChanged();

                // In kiosk mode, auto-import rows from the configured source.
                if ( !mKioskSourcePath.isEmpty() )
                {
                        QStringList header;
                        auto rows = readSourceRows( mKioskSourcePath, &header );
                        importRows( rows, header );
                }

                // Always (re)apply locked fields -- must happen after
                // refreshFields()/importRows so the model has its columns
                // and rows populated.
                mJobsModel.setLockedFields( mKioskLockedFields );

                updateExternalSourceBanner();

                if ( mKioskSourcePath.isEmpty()
                     && mModel && mModel->externalDataSource().isValid()
                     && mModel->externalDataSource().refreshOnOpen )
                {
                        const auto& src = mModel->externalDataSource();
                        const QString credKey = src.credentialKey();
                        if ( credKey.isEmpty() || datasource::SecretStore::hasSecret( credKey ) )
                        {
                                mExternalAutoLoaded = true;
                                refreshExternalSource();
                        }
                }
        }


        ///
        /// Configure kiosk source pre-fill.
        ///
        void FillView::setKioskSource( const QString& path, const QStringList& lockedFields )
        {
                mKioskSourcePath = path;
                mKioskLockedFields = lockedFields;
                mJobsModel.setLockedFields( lockedFields );
        }


        void FillView::setRibbonHosted( bool hosted )
        {
                mRibbonHosted = hosted;
                const bool showInline = !mRibbonHosted;

                if ( pagePrintButton )
                {
                        pagePrintButton->setVisible( mRibbonHosted );
                }

                // In the designer this page is the Print tab; the standalone kiosk keeps its own name for it
                titleLabel->setText( mRibbonHosted ? tr( "Print" ) : tr( "Fill" ) );

                // The ribbon's Printer group shows the destination: no second copy in the footer (the box
                // stays, hidden, as the value everything reads)
                destinationLabel->setVisible( showInline );
                destinationCombo->setVisible( showInline );

                // The ribbon has Refresh: the source card keeps Settings and Unlink only
                if ( mBannerRefreshBtn )
                {
                        mBannerRefreshBtn->setVisible( showInline );
                }

                addRowButton->setVisible( showInline );
                removeRowButton->setVisible( showInline );
                clearButton->setVisible( showInline );
                importCsvButton->setVisible( showInline );
                importExcelButton->setVisible( showInline );
                exportCsvButton->setVisible( showInline );
                exportExcelButton->setVisible( showInline );
                if ( linkGoogleSheetsButton )
                {
                        linkGoogleSheetsButton->setVisible( showInline );
                }
                if ( linkExternalSourceButton )
                {
                        linkExternalSourceButton->setVisible( showInline );
                }
                if ( refreshExternalSourceButton )
                {
                        refreshExternalSourceButton->setVisible( showInline );
                }
                printButton->setVisible( showInline );
                systemDialogButton->setVisible( showInline );
                if ( printHistoryButton )
                {
                        printHistoryButton->setVisible( showInline );
                }

                updateView();
        }


        bool FillView::isRibbonHosted() const
        {
                return mRibbonHosted;
        }


        void FillView::checkAllRows()
        {
                mJobsModel.setAllDoPrint( true );
        }


        void FillView::uncheckAllRows()
        {
                mJobsModel.setAllDoPrint( false );
        }


        int FillView::fillRowCount() const
        {
                return mJobsModel.jobs().size();
        }


        ///
        /// Set the row filter text.  Empty text shows every row.
        ///
        void FillView::setRowFilter( const QString& text )
        {
                if ( !mFilterEdit )
                {
                        return;
                }
                mFilterEdit->blockSignals( true );
                mFilterEdit->setText( text );
                mFilterEdit->blockSignals( false );
                applyRowFilter();
        }


        ///
        /// Current row filter text ("" when no filter is active).
        ///
        QString FillView::rowFilter() const
        {
                return mFilterEdit ? mFilterEdit->text() : QString();
        }


        ///
        /// Hide the rows whose cells do not contain the filter text, matching any
        /// column case-insensitively.  This is a view concern only: checked state,
        /// quantity and the print summary are untouched, so a hidden checked row
        /// still prints.
        ///
        void FillView::applyRowFilter()
        {
                if ( !jobsTable )
                {
                        return;
                }

                const QString needle = mFilterEdit ? mFilterEdit->text().trimmed() : QString();
                const QList<FillJob> jobs = mJobsModel.jobs();
                const QStringList fields = mJobsModel.fieldNames();
                const int total = jobs.size();
                int visible = 0;

                for ( int row = 0; row < total; ++row )
                {
                        bool match = needle.isEmpty();
                        if ( !match )
                        {
                                const FillJob& job = jobs.at( row );
                                QString haystack = QString::number( job.quantity );
                                for ( const auto& field : fields )
                                {
                                        haystack += ' ';
                                        haystack += job.values.value( field );
                                }
                                match = haystack.contains( needle, Qt::CaseInsensitive );
                        }
                        jobsTable->setRowHidden( row, !match );
                        if ( match )
                        {
                                ++visible;
                        }
                }

                const bool filtering = !needle.isEmpty();
                if ( mFilterClearButton )
                {
                        mFilterClearButton->setEnabled( filtering );
                }
                if ( mFilterCountLabel )
                {
                        mFilterCountLabel->setVisible( filtering );
                        if ( filtering )
                        {
                                mFilterCountLabel->setText( tr( "Showing %1 of %2 rows" )
                                                                   .arg( visible ).arg( total ) );
                        }
                }
        }


        ///
        /// Read all rows from a CSV, TSV, or .xlsx file.
        ///
        /// Data formats that the old Merge dialog offered, mapped to the backend that reads them
        static QString legacyMergeId( const QString& fmt )
        {
                if ( fmt == QStringLiteral( "json" ) )        return QStringLiteral( "Json/Array" );
                if ( fmt == QStringLiteral( "jsonl" ) )       return QStringLiteral( "Json/Lines" );
                if ( fmt == QStringLiteral( "colon" ) )       return QStringLiteral( "Text/Colon/Line1Keys" );
                if ( fmt == QStringLiteral( "colon-nokeys" ) ) return QStringLiteral( "Text/Colon" );
                if ( fmt == QStringLiteral( "csv-nokeys" ) )  return QStringLiteral( "Text/Comma" );
                if ( fmt == QStringLiteral( "tsv-nokeys" ) )  return QStringLiteral( "Text/Tab" );
                return QString();
        }


        QList<QMap<QString,QString>> FillView::readSourceRows( const QString& path,
                                                               QStringList*   headerOut,
                                                               const QString& format,
                                                               const QString& sheetName,
                                                               QString*       errorOut ) const
        {
                QList<QMap<QString,QString>> rows;
                if ( path.isEmpty() )
                {
                        if ( errorOut ) *errorOut = tr( "File not found: %1" ).arg( path );
                        return rows;
                }

                QFileInfo info( path );
                if ( !info.exists() || !info.isFile() )
                {
                        if ( errorOut ) *errorOut = tr( "File not found: %1" ).arg( path );
                        return rows;
                }

                const QString fmt = format.trimmed().isEmpty()
                        ? model::ExternalDataSource::detectFileFormat( path )
                        : format.trimmed().toLower();

                QString legacyId = legacyMergeId( fmt );
                if ( fmt == QStringLiteral( "csv-nokeys" ) )
                {
                        // Spreadsheets in many countries write ';' even without a header row
                        QFile probe( path );
                        if ( probe.open( QIODevice::ReadOnly | QIODevice::Text ) )
                        {
                                const QByteArray head = probe.peek( 4096 ).split( '\n' ).value( 0 );
                                if ( head.count( ';' ) > head.count( ',' ) )
                                {
                                        legacyId = QStringLiteral( "Text/Semicolon" );
                                }
                        }
                }
                if ( !legacyId.isEmpty() )
                {
                        // Formats the old Merge dialog knew (JSON, JSON Lines, colon separated, files without a header row)
                        std::unique_ptr<merge::Merge> legacy( merge::Factory::createMerge( legacyId ) );
                        if ( !legacy )
                        {
                                if ( errorOut ) *errorOut = tr( "This data format is not available." );
                                return rows;
                        }
                        legacy->setSource( path );
                        const QStringList keys = legacy->keys();
                        if ( legacy->recordList().isEmpty() || keys.isEmpty() )
                        {
                                if ( errorOut ) *errorOut = tr( "No records could be read from %1. Check that the file matches the chosen format." ).arg( path );
                                return rows;
                        }
                        if ( headerOut ) *headerOut = keys;
                        for ( const auto& record : legacy->recordList() )
                        {
                                QMap<QString,QString> row;
                                for ( const QString& key : keys )
                                {
                                        row.insert( key, record.value( key ) );
                                }
                                rows.append( row );
                        }
                        return rows;
                }

                if ( fmt == QStringLiteral( "xlsx" ) )
                {
#ifdef GLABELS_FILL_NO_XLSX
                        if ( errorOut ) *errorOut = tr( "Excel import is not available in this build." );
                        return rows;
#else
                        QXlsx::Document xlsx( path );
                        if ( !xlsx.load() )
                        {
                                if ( errorOut ) *errorOut = tr( "File not found: %1" ).arg( path );
                                return rows;
                        }
                        if ( !sheetName.trimmed().isEmpty() )
                        {
                                xlsx.selectSheet( sheetName.trimmed() );
                        }
                        QXlsx::CellRange dim = xlsx.dimension();
                        int maxRow = dim.lastRow();
                        int maxCol = dim.lastColumn();
                        if ( maxRow < 1 || maxCol < 1 )
                        {
                                return rows;
                        }

                        QStringList header;
                        for ( int c = 1; c <= maxCol; ++c )
                        {
                                header.append( xlsx.read( 1, c ).toString() );
                        }
                        if ( headerOut ) *headerOut = header;

                        for ( int r = 2; r <= maxRow; ++r )
                        {
                                QMap<QString,QString> row;
                                for ( int c = 1; c <= maxCol; ++c )
                                {
                                        row.insert( header.at(c-1), xlsx.read( r, c ).toString() );
                                }
                                rows.append( row );
                        }
#endif // GLABELS_FILL_NO_XLSX
                }
                else
                {
                        // CSV / TSV
                        QFile file( path );
                        if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
                        {
                                if ( errorOut ) *errorOut = tr( "File not found: %1" ).arg( path );
                                return rows;
                        }
                        QChar delimiter = ( fmt == QStringLiteral( "tsv" ) )
                                ? QLatin1Char( '\t' )
                                : QLatin1Char( ',' );
                        if ( fmt != QStringLiteral( "tsv" ) )
                        {
                                // CSV from a spreadsheet in many countries uses ';' (or '|'): pick the separator the header line uses most
                                const QByteArray head = file.peek( 4096 ).split( '\n' ).value( 0 );
                                const int commas = head.count( ',' ), semicolons = head.count( ';' ), pipes = head.count( '|' );
                                if ( semicolons > commas && semicolons >= pipes )
                                {
                                        delimiter = QLatin1Char( ';' );
                                }
                                else if ( pipes > commas && pipes > semicolons )
                                {
                                        delimiter = QLatin1Char( '|' );
                                }
                        }
                        QStringList header;
                        bool first = true;
                        QTextStream in( &file );
                        while ( !in.atEnd() )
                        {
                                QStringList cells = parseCsvLine( in.readLine(), delimiter );
                                if ( first )
                                {
                                        header = cells;
                                        first = false;
                                        if ( headerOut ) *headerOut = header;
                                        continue;
                                }
                                QMap<QString,QString> row;
                                for ( int i = 0; i < cells.size() && i < header.size(); ++i )
                                {
                                        row.insert( header.at(i), cells.at(i) );
                                }
                                rows.append( row );
                        }
                }
                return rows;
        }


        ///
        /// Page became visible -- take over the model's merge.
        ///
        void FillView::showEvent( QShowEvent* event )
        {
                QWidget::showEvent( event );
                if ( mModel )
                {
                        installFillMerge();
                        seedRowsFromLegacyMerge();

                        // A label with no fields prints the same on every label: start with one row that fills a sheet, so
                        // Print works at once (the old Print page did this); change Qty or Start at position for less
                        if ( mRibbonHosted && mJobsModel.rowCount() == 0 && mJobsModel.fieldNames().isEmpty()
                             && !mModel->externalDataSource().isValid() && mModel->frame() )
                        {
                                FillJob job;
                                job.quantity = qMax( 1, mModel->frame()->nLabels() );
                                job.doPrint  = true;
                                mJobsModel.setJobs( QList<FillJob>{ job } );
                        }
                        onFormChanged();
                }
        }


        ///
        /// Page hidden -- restore the model's original merge.
        ///
        void FillView::hideEvent( QHideEvent* event )
        {
                QWidget::hideEvent( event );
                restoreMerge();
        }


        void FillView::keyPressEvent( QKeyEvent* event )
        {
                if ( mPreviewExpanded && event->key() == Qt::Key_Escape )
                {
                        setPreviewExpanded( false );
                        event->accept();
                        return;
                }
                QWidget::keyPressEvent( event );
        }


        ///
        /// Available printers changed handler
        ///
        void FillView::onAvailablePrintersChanged( QStringList printers )
        {
                auto saved = destinationCombo->currentText();
                loadDestinations( printers );
                setDestination( saved );
        }


        ///
        /// Model changed handler
        ///
        void FillView::onModelChanged()
        {
                if ( !mModel )
                {
                        return;
                }

                startPositionSpin->setRange( 1, mModel->frame()->nLabels() );

                productLabel->setText( tr("%1 · %2 per sheet")
                                       .arg( mModel->tmplate().name() )
                                       .arg( mModel->frame()->nLabels() ) );

                refreshFields();

                onFormChanged();
        }


        ///
        /// Update the field-name set of the jobs model when it changes.
        ///
        void FillView::refreshFields()
        {
                QStringList fields = collectFieldNames();
                if ( fields != mJobsModel.fieldNames() )
                {
                        mJobsModel.setFieldNames( fields );
                        // Ensure each existing job has all field keys.
                        auto jobs = mJobsModel.jobs();
                        for ( auto& job : jobs )
                        {
                                for ( const auto& f : fields )
                                {
                                        if ( !job.values.contains( f ) )
                                        {
                                                job.values.insert( f, QString() );
                                        }
                                }
                        }
                        mJobsModel.setJobs( jobs );
                        // Re-apply locked fields after the model reset so the
                        // view re-queries flags() with the correct lock state.
                        mJobsModel.setLockedFields( mKioskLockedFields );

                        // A field the label just started using may be fed by a column we already hold.
                        reapplySourceMapping();
                }
        }


        ///
        /// Fill the table's fields again from the rows the source last returned -- a live
        /// source or an imported file -- using the column map.  Qty, Print and hand-typed
        /// values stay.
        ///
        void FillView::reapplySourceMapping()
        {
                if ( !mModel || mReprintHold || mModel->sourceRows().isEmpty() )
                {
                        return;
                }
                mAppliedColumnMap = mModel->externalDataSource().columnMap;
                mergeExternalRows( mModel->sourceRows(),
                                   mModel->sourceColumns(),
                                   mModel->externalDataSource().matchKeyField,
                                   true );
        }


        ///
        /// Tell the model what the table holds, so the editor can show a row on the label.
        ///
        void FillView::publishFillRows()
        {
                if ( !mModel )
                {
                        return;
                }
                QList<QMap<QString,QString>> rows;
                rows.reserve( mJobsModel.jobs().size() );
                for ( const auto& job : mJobsModel.jobs() )
                {
                        rows.append( job.values );
                }
                mModel->setFillRows( rows );
        }


        ///
        /// Show or hide the strip that asks for column choices.
        ///
        void FillView::updateUnmappedStrip()
        {
                if ( !mUnmappedStrip )
                {
                        return;
                }

                QStringList names;
                if ( mModel && !mModel->sourceColumns().isEmpty() )
                {
                        for ( const auto& b : model::FieldBindings::needingColumn( model::FieldBindings::compute( *mModel ) ) )
                        {
                                names.append( b.field );
                        }
                }

                // The kiosk operator cannot fix a mapping; the person who built the label does that.
                const bool show = mRibbonHosted && !names.isEmpty();
                if ( show )
                {
                        const QString list = names.join( QStringLiteral( ", " ) );
                        mUnmappedLabel->setText( names.size() == 1
                                                 ? tr( "1 label field has no column: %1" ).arg( list )
                                                 : tr( "%1 label fields have no column: %2" ).arg( names.size() ).arg( list ) );
                }
                mUnmappedStrip->setVisible( show );
        }


        ///
        /// Form changed -- rebuild the in-memory merge from the visible rows
        /// and refresh the preview.
        ///
        void FillView::onFormChanged()
        {
                if ( !mModel || mBlocked )
                {
                        return;
                }

                mBlocked = true;

                if ( mInstalled )
                {
                        auto* fm = dynamic_cast<FillMerge*>( mModel->merge() );
                        if ( fm )
                        {
                                QStringList fields = mJobsModel.fieldNames();
                                QList<merge::Record> records = buildRecords( visibleJobs() );
                                fm->setRecords( fields, records ); // triggers renderer refresh
                        }
                }

                applyPrintOptions();
                applyNumberingOverrides();

                updateView();
                publishFillRows();
                updateUnmappedStrip();

                mBlocked = false;
        }


        ///
        /// Update the summary / page navigation.
        ///
        void FillView::updateView()
        {
                int nItems = mRenderer.nItems();
                int nPages = mRenderer.nPages();

                QString desc;
                if ( nItems == 0 )
                {
                        // Say why, and what to do next, instead of "0 items on 1 page"
                        if ( mJobsModel.rowCount() == 0 )
                        {
                                desc = tr( "No rows yet. Refresh the data source, import a file, or add a row." );
                        }
                        else if ( !checkedJobs().isEmpty() )
                        {
                                // Ticked rows exist: either none would print a label, or this preview mode shows none
                                desc = ( mJobsModel.checkedQuantity() == 0 )
                                               ? tr( "The ticked rows all have quantity 0." )
                                               : tr( "Nothing to show in this preview. Choose another preview, or select a row. Print still prints the ticked rows." );
                        }
                        else
                        {
                                desc = mRibbonHosted ? tr( "No rows are ticked to print. Tick Print on a row, or use Check all." )
                                                     : tr( "No rows are ticked to print. Tick Print on a row." );
                        }
                }
                else if ( nPages <= 1 )
                {
                        desc = ( nItems == 1 ? tr( "Will print %n item on 1 page.", nullptr, nItems )
                                             : tr( "Will print %n items on 1 page.", nullptr, nItems ) );
                }
                else
                {
                        desc = ( nItems == 1 ? tr( "Will print %n item on %1 pages.", nullptr, nItems )
                                             : tr( "Will print %n items on %1 pages.", nullptr, nItems ) ).arg( nPages );
                }
                printDescriptionLabel->setText( desc );

                pageSpin->blockSignals( true );
                pageSpin->setRange( 1, qMax( 1, nPages ) );
                pageSpin->setEnabled( nPages > 0 );
                pageSpin->blockSignals( false );
                nPagesLabel->setText( nPages > 0 ? QString::number( nPages ) : QStringLiteral( "-" ) );

                bool canPrint = mJobsModel.checkedQuantity() > 0;
                printButton->setEnabled( canPrint );
                systemDialogButton->setEnabled( canPrint );
                if ( pagePrintButton )
                {
                        pagePrintButton->setEnabled( canPrint );
                        const int nLabels = mJobsModel.checkedQuantity() * ( copiesSpin ? copiesSpin->value() : 1 );
                        pagePrintButton->setText( nLabels == 0 ? tr( "Print" )
                                                  : ( nLabels == 1 ? tr( "Print 1 label" ) : tr( "Print %1 labels" ).arg( nLabels ) ) );
                }
                emit printAvailabilityChanged( canPrint );
                emit fillRowCountChanged( mJobsModel.rowCount() );

                mRenderer.setIPage( pageSpin->value() - 1 );
        }


        ///
        /// Add a row
        ///
        void FillView::onAddRowClicked()
        {
                mJobsModel.appendJob();
        }


        ///
        /// Remove selected rows
        ///
        void FillView::onRemoveRowClicked()
        {
                auto selection = jobsTable->selectionModel()->selectedRows();
                std::sort( selection.begin(), selection.end(),
                           []( const QModelIndex& a, const QModelIndex& b ){ return a.row() > b.row(); } );
                for ( const auto& idx : selection )
                {
                        mJobsModel.removeRow( idx.row() );
                }
        }


        ///
        /// Clear all rows
        ///
        void FillView::onClearClicked()
        {
                mJobsModel.clear();
                if ( mModel && !mModel->externalDataSource().isValid() )
                {
                        mAppliedColumnMap.clear();
                        mBoundFields.clear();
                        mModel->clearSourceData();
                }
                onFormChanged();
        }


        ///
        /// View mode changed
        ///
        void FillView::onViewModeChanged()
        {
                onFormChanged();
        }


        ///
        /// Table selection changed -- only relevant in "selected row" mode.
        ///
        void FillView::onSelectionChanged()
        {
                if ( viewModeCombo->currentIndex() == 0 )
                {
                        onFormChanged();
                }
        }


        ///
        /// Jobs data changed -- refresh preview.
        ///
        void FillView::onJobsDataChanged()
        {
                applyRowFilter();
                onFormChanged();
        }


        ///
        /// Import CSV
        ///
        void FillView::onImportCsvClicked()
        {
                QString path = QFileDialog::getOpenFileName( this, tr("Import CSV"), QString(),
                                                             tr("CSV / TSV files (*.csv *.tsv);;All files (*)") );
                if ( path.isEmpty() ) return;

                QString error;
                if ( !importFile( path, QString(), &error ) )
                {
                        QMessageBox::warning( this, tr("Import CSV"),
                                              error.isEmpty() ? tr("Could not open file %1.").arg(path) : error );
                }
        }


        ///
        /// Import Excel (.xlsx)
        ///
        void FillView::onImportExcelClicked()
        {
#ifdef GLABELS_FILL_NO_XLSX
                QMessageBox::information( this, tr("Import Excel"),
                                          tr("Excel import is not available in this build. Use CSV instead.") );
#else
                QString path = QFileDialog::getOpenFileName( this, tr("Import Excel"), QString(),
                                                             tr("Excel files (*.xlsx);;All files (*)") );
                if ( path.isEmpty() ) return;

                QString error;
                if ( !importFile( path, QStringLiteral( "xlsx" ), &error ) )
                {
                        QMessageBox::warning( this, tr("Import Excel"),
                                              error.isEmpty() ? tr("Could not read %1.").arg(path) : error );
                }
#endif
        }


        ///
        /// Export CSV
        ///
        void FillView::onExportCsvClicked()
        {
                QString path = QFileDialog::getSaveFileName( this, tr("Export CSV"), QString(),
                                                             tr("CSV files (*.csv)") );
                if ( path.isEmpty() ) return;

                QFile file( path );
                if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) )
                {
                        QMessageBox::warning( this, tr("Export CSV"), tr("Could not write %1.").arg(path) );
                        return;
                }

                QStringList header;
                header << "Qty" << "Print" << mJobsModel.fieldNames();

                QTextStream out( &file );
                out << header.join( ',' ) << "\n";

                for ( const auto& job : mJobsModel.jobs() )
                {
                        QStringList cells;
                        cells << QString::number( job.quantity )
                              << ( job.doPrint ? "1" : "0" );
                        for ( const auto& f : mJobsModel.fieldNames() )
                        {
                                cells << csvQuote( job.values.value( f ) );
                        }
                        out << cells.join( ',' ) << "\n";
                }
        }


        ///
        /// Export Excel (.xlsx)
        ///
        void FillView::onExportExcelClicked()
        {
#ifdef GLABELS_FILL_NO_XLSX
                QMessageBox::information( this, tr("Export Excel"),
                                          tr("Excel export is not available in this build. Use CSV instead.") );
#else
                QString path = QFileDialog::getSaveFileName( this, tr("Export Excel"), QString(),
                                                             tr("Excel files (*.xlsx)") );
                if ( path.isEmpty() ) return;

                QXlsx::Document xlsx;
                xlsx.write( 1, 1, "Qty" );
                xlsx.write( 1, 2, "Print" );
                int col = 3;
                for ( const auto& f : mJobsModel.fieldNames() )
                {
                        xlsx.write( 1, col++, f );
                }

                int row = 2;
                for ( const auto& job : mJobsModel.jobs() )
                {
                        xlsx.write( row, 1, job.quantity );
                        xlsx.write( row, 2, job.doPrint ? "1" : "0" );
                        int c = 3;
                        for ( const auto& f : mJobsModel.fieldNames() )
                        {
                                xlsx.write( row, c++, job.values.value( f ) );
                        }
                        ++row;
                }

                if ( !xlsx.saveAs( path ) )
                {
                        QMessageBox::warning( this, tr("Export Excel"), tr("Could not write %1.").arg(path) );
                }
#endif
        }


        ///
        /// Print -- sends the checked rows to the printer.
        ///
        ///
        /// What the ticked rows would print, independent of the start position: used to notice
        /// that the same labels are about to be printed twice in a row.
        ///
        QByteArray FillView::printSignature() const
        {
                QCryptographicHash hash( QCryptographicHash::Sha1 );
                const QStringList fields = mJobsModel.fieldNames();
                for ( const auto& job : checkedJobs() )
                {
                        hash.addData( QByteArray::number( job.quantity ) );
                        for ( const QString& f : fields )
                        {
                                hash.addData( job.values.value( f ).toUtf8() );
                                hash.addData( QByteArrayView( "\x1f", 1 ) );
                        }
                        hash.addData( QByteArrayView( "\x1e", 1 ) );
                }
                hash.addData( QByteArray::number( copiesSpin ? copiesSpin->value() : 1 ) );
                // Continued numbering means the same rows print different numbers
                const QMap<QString,QString> starts = numberingStartValues();
                for ( auto it = starts.constBegin(); it != starts.constEnd(); ++it )
                {
                        hash.addData( ( it.key() + QLatin1Char( '=' ) + it.value() ).toUtf8() );
                        hash.addData( QByteArrayView( "\x1d", 1 ) );
                }
                return hash.result();
        }


        ///
        /// A job was sent to a printer: remember what it was, and on sheet labels move "Start at
        /// position" past the labels just used so the next job continues on the same sheet.
        /// With "Continue numbering from the last job" ticked, also remember where each counting
        /// variable ended so the next job starts there.  Cancelled jobs never get here.
        ///
        void FillView::notePrinted( int nLabels, bool onSheets,
                                    PrintHistory::DestinationKind kind, const QString& printerName )
        {
                mLastPrintSignature = printSignature();
                mLastPrintAt        = QDateTime::currentDateTime();

                // The job that just printed started here; everything below describes that job, so the
                // position is only advanced at the end (changing it re-renders the preview)
                const int startBefore = startPositionSpin->value();

                // Zebra output renders one bitmap per template, so its counters do not count per label
                // and there is nothing to carry forward
                if ( mModel && nLabels > 0 && kind != PrintHistory::DestinationKind::Zebra
                     && continueNumberingCheck && continueNumberingCheck->isChecked() )
                {
                        // The renderer still holds the job that just printed (records, start
                        // position, collation), so its simulation is exactly what went out.
                        const QMap<QString,QString> end = mRenderer.simulatedVariableEndValues();
                        mCarryValues.clear();
                        for ( const auto& v : mModel->constVariables() )
                        {
                                if ( v.increment() != model::Variable::Increment::NEVER )
                                {
                                        mCarryValues.insert( v.name(), end.value( v.name(), v.initialValue() ) );
                                }
                        }
                        applyNumberingOverrides();
                }

                // Only a printer that really holds a sheet uses up labels: a PDF file (or a "print to PDF" / XPS /
                // OneNote virtual printer) has no sheet, so the next job must start at the first label again.
                // Advancing there left a blank block at the start of the next PDF.
                const QString lowerPrinter = printerName.toLower();
                const bool virtualOutput = kind == PrintHistory::DestinationKind::Pdf
                        || lowerPrinter.contains( QStringLiteral( "pdf" ) )
                        || lowerPrinter.contains( QStringLiteral( "xps" ) )
                        || lowerPrinter.contains( QStringLiteral( "onenote" ) )
                        || lowerPrinter.contains( QStringLiteral( "fax" ) );

                if ( onSheets && !virtualOutput && mModel && nLabels > 0 )
                {
                        const int perSheet = mModel->frame()->nLabels();
                        if ( perSheet > 0 )
                        {
                                // The caller refreshes the view afterwards
                                const QSignalBlocker blocker( startPositionSpin );
                                startPositionSpin->setValue( ( ( startBefore - 1 + nLabels ) % perSheet ) + 1 );
                        }
                }

                // Remember the job for the local print history (Reprint).  Only rows
                // with a positive quantity actually print, so only they are recorded.
                if ( kind == PrintHistory::DestinationKind::None )
                {
                        return;
                }

                PrintHistory::Job job;
                job.time          = mLastPrintAt;
                job.labelName     = mModel ? mModel->shortName() : QString();
                if ( mModel )
                {
                        job.brand = mModel->tmplate().brand();
                        job.part  = mModel->tmplate().part();
                }
                job.printer       = printerName;
                job.kind          = kind;
                job.nLabels       = nLabels;
                job.startPosition = startBefore;
                for ( const auto& j : checkedJobs() )
                {
                        if ( j.quantity <= 0 )
                        {
                                continue;
                        }
                        PrintHistory::Row row;
                        row.quantity = j.quantity;
                        row.values   = j.values;
                        job.rows.append( row );
                }
                PrintHistory::record( job );
        }


        ///
        /// Load a past job's rows back into the table (Reprint), all Print-checked.
        /// This never prints anything; the person reviews and presses Print themselves.
        ///
        void FillView::loadJobRows( const QList<PrintHistory::Row>& rows )
        {
                QList<FillJob> jobs;
                for ( const auto& row : rows )
                {
                        FillJob job;
                        job.quantity = row.quantity > 0 ? row.quantity : 1;
                        job.doPrint  = true;
                        job.values   = row.values;
                        jobs.append( job );
                }
                mJobsModel.setJobs( jobs );

                // A linked source (Sheets, Redash, file) is kept with its column choices, but it must not
                // refresh over the reprinted rows until the person presses Refresh.  Without a linked
                // source there is nothing to keep: forget rows that came from an old import.
                if ( mModel && mModel->externalDataSource().isValid() )
                {
                        mReprintHold = true;
                }
                else if ( mModel )
                {
                        mModel->clearSourceData();
                }

                publishFillRows();
                onFormChanged();
        }


        ///
        /// Name -> value overrides the next job starts its counters from: the carried
        /// end values of the previous job while "Continue numbering from the last
        /// job" is on.  Empty when the option is off or nothing was carried yet --
        /// in that case the label's own initial values apply (an override with the
        /// initial value would render exactly the same).
        ///
        QMap<QString,QString> FillView::numberingStartValues() const
        {
                QMap<QString,QString> start;

                if ( !mModel || !continueNumberingCheck || !continueNumberingCheck->isChecked() )
                {
                        return start;
                }

                for ( const auto& v : mModel->constVariables() )
                {
                        if ( v.increment() != model::Variable::Increment::NEVER )
                        {
                                const auto it = mCarryValues.constFind( v.name() );
                                if ( it != mCarryValues.constEnd() )
                                {
                                        start.insert( v.name(), it.value() );
                                }
                        }
                }

                return start;
        }


        ///
        /// Push the current numbering start values into the renderer -- the sheet preview,
        /// Print and the system dialog all render through it, so they show what will
        /// print -- and refresh the caption.  Runtime only; the model is never modified.
        ///
        void FillView::applyNumberingOverrides()
        {
                mRenderer.setVariableStartValues( numberingStartValues() );
                updateNumberingCaption();
        }


        ///
        /// The print options row: everything the old Print page offered beyond the rows and
        /// the start position (copies, collation, groups, outlines, crop marks, reverse).
        /// The old page's print range (whole sheets / positions from-to) is the rows'
        /// quantities plus Start at position and Copies here.
        ///
        QWidget* FillView::createPrintOptionsRow()
        {
                auto* row = new QWidget( this );
                row->setObjectName( QStringLiteral( "printOptionsRow" ) );
                auto* layout = new QHBoxLayout( row );
                layout->setContentsMargins( 0, 0, 0, 0 );
                layout->setSpacing( 10 );

                auto* caption = new QLabel( tr( "Print options" ), row );
                caption->setProperty( "role", QStringLiteral( "caption" ) );
                layout->addWidget( caption, 0, Qt::AlignVCenter );

                auto* copiesLabel = new QLabel( tr( "Copies:" ), row );
                copiesSpin = new QSpinBox( row );
                copiesSpin->setObjectName( QStringLiteral( "copiesSpin" ) );
                copiesSpin->setRange( 1, 9999 );
                copiesSpin->setValue( 1 );
                copiesSpin->setAccessibleName( tr( "Copies" ) );
                copiesSpin->setToolTip( tr( "Print the whole job this many times." ) );
                copiesLabel->setBuddy( copiesSpin );
                layout->addWidget( copiesLabel, 0, Qt::AlignVCenter );
                layout->addWidget( copiesSpin, 0, Qt::AlignVCenter );

                collateCombo = new QComboBox( row );
                collateCombo->setObjectName( QStringLiteral( "collateCombo" ) );
                collateCombo->addItem( tr( "Collated (1,2,3 1,2,3)" ) );
                collateCombo->addItem( tr( "Uncollated (1,1 2,2 3,3)" ) );
                collateCombo->setAccessibleName( tr( "Collation" ) );
                collateCombo->setToolTip( tr( "With more than one copy: print each set in order, or every copy of a row together." ) );
                layout->addWidget( collateCombo, 0, Qt::AlignVCenter );

                groupsCombo = new QComboBox( row );
                groupsCombo->setObjectName( QStringLiteral( "groupsCombo" ) );
                groupsCombo->addItem( tr( "Groups are contiguous" ) );
                groupsCombo->addItem( tr( "Groups start on a new page" ) );
                groupsCombo->setAccessibleName( tr( "Groups" ) );
                groupsCombo->setToolTip( tr( "With more than one copy: a group is one set (collated) or all copies of one row (uncollated). "
                                             "Groups can follow each other or each start on a new sheet." ) );
                layout->addWidget( groupsCombo, 0, Qt::AlignVCenter );

                layout->addSpacing( 6 );
                printOutlinesCheck = new QCheckBox( tr( "Print outlines" ), row );
                printOutlinesCheck->setObjectName( QStringLiteral( "printOutlinesCheck" ) );
                printCropMarksCheck = new QCheckBox( tr( "Print crop marks" ), row );
                printCropMarksCheck->setObjectName( QStringLiteral( "printCropMarksCheck" ) );
                printReverseCheck = new QCheckBox( tr( "Print in reverse (a mirror image)" ), row );
                printReverseCheck->setObjectName( QStringLiteral( "printReverseCheck" ) );
                layout->addWidget( printOutlinesCheck, 0, Qt::AlignVCenter );
                layout->addWidget( printCropMarksCheck, 0, Qt::AlignVCenter );
                layout->addWidget( printReverseCheck, 0, Qt::AlignVCenter );
                layout->addStretch( 1 );

                auto refresh = [this]() { onFormChanged(); };
                connect( copiesSpin, QOverload<int>::of( &QSpinBox::valueChanged ), this, refresh );
                connect( collateCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, refresh );
                connect( groupsCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, refresh );
                connect( printOutlinesCheck, &QCheckBox::toggled, this, refresh );
                connect( printCropMarksCheck, &QCheckBox::toggled, this, refresh );
                connect( printReverseCheck, &QCheckBox::toggled, this, refresh );

                return row;
        }


        ///
        /// Push the print options into the renderer behind the preview and every print path.
        ///
        void FillView::applyPrintOptions()
        {
                const int  copies     = copiesSpin ? copiesSpin->value() : 1;
                const bool manyCopies = copies > 1;
                if ( collateCombo ) collateCombo->setEnabled( manyCopies );
                if ( groupsCombo )  groupsCombo->setEnabled( manyCopies );

                mRenderer.setStartItem( startPositionSpin->value() - 1 );
                mRenderer.setNCopies( copies );
                mRenderer.setIsCollated( !collateCombo || collateCombo->currentIndex() == 0 );
                mRenderer.setAreGroupsContiguous( !groupsCombo || groupsCombo->currentIndex() == 0 );
                mRenderer.setPrintOutlines( printOutlinesCheck && printOutlinesCheck->isChecked() );
                mRenderer.setPrintCropMarks( printCropMarksCheck && printCropMarksCheck->isChecked() );
                mRenderer.setPrintReverse( printReverseCheck && printReverseCheck->isChecked() );
        }


        ///
        /// A large window with the sheet exactly as the renderer prints it (same PageRenderer as Print), a
        /// page selector tied to the page spin, and Esc to close.
        ///
        void FillView::showFullScreenPreview()
        {
                QDialog dialog( this );
                dialog.setWindowTitle( tr( "Print preview" ) );
                dialog.setSizeGripEnabled( true );

                auto* layout = new QVBoxLayout( &dialog );
                layout->setContentsMargins( 12, 12, 12, 12 );
                layout->setSpacing( 8 );

                auto* view = new Preview( &dialog );
                view->setRenderer( &mRenderer );
                view->setMinimumSize( 300, 300 );
                layout->addWidget( view, 1 );

                auto* row = new QHBoxLayout();
                row->setSpacing( 8 );
                row->addWidget( new QLabel( tr( "Page" ), &dialog ) );
                auto* pageBox = new QSpinBox( &dialog );
                pageBox->setAccessibleName( tr( "Page" ) );
                pageBox->setRange( pageSpin->minimum(), pageSpin->maximum() );
                pageBox->setValue( pageSpin->value() );
                row->addWidget( pageBox );
                auto* pagesLabel = new QLabel( tr( "of %1" ).arg( pageSpin->maximum() ), &dialog );
                row->addWidget( pagesLabel );
                row->addStretch( 1 );
                auto* closeButton = new QPushButton( tr( "Close" ), &dialog );
                closeButton->setDefault( true );
                row->addWidget( closeButton );
                layout->addLayout( row );

                connect( pageBox, QOverload<int>::of( &QSpinBox::valueChanged ), pageSpin, &QSpinBox::setValue );
                connect( closeButton, &QPushButton::clicked, &dialog, &QDialog::accept );

                dialog.showMaximized();
                dialog.exec();
        }


        void FillView::setPreviewExpanded( bool expanded )
        {
                mPreviewExpanded = expanded;
                if ( mRowsPane )
                {
                        mRowsPane->setVisible( !expanded );
                }

                // The sheet is as tall as the room it gets: give the expanded preview every pixel. The source
                // banner and the unmapped strip step aside (they come back with the rows), and the preview may
                // be shorter than its usual minimum instead of spilling over the page controls below it.
                if ( expanded )
                {
                        if ( mExternalBanner )
                        {
                                mExternalBanner->setVisible( false );
                        }
                        if ( mUnmappedStrip )
                        {
                                mUnmappedStrip->setVisible( false );
                        }
                }
                if ( preview )
                {
                        preview->setMinimumSize( QSize( 160, 160 ) );   // it scales the sheet to whatever room it gets
                }
                if ( !expanded )
                {
                        updateExternalSourceBanner();
                        updateUnmappedStrip();
                }
                if ( mPreviewCard )
                {
                        if ( expanded )
                        {
                                mPreviewCard->setMinimumWidth( 360 );
                                mPreviewCard->setMaximumWidth( QWIDGETSIZE_MAX );
                        }
                        else
                        {
                                mPreviewCard->setFixedWidth( 360 );
                        }
                        if ( mMiddleRow )
                        {
                                mMiddleRow->setStretchFactor( mPreviewCard, expanded ? 1 : 0 );
                        }
                }
                if ( expandPreviewButton )
                {
                        expandPreviewButton->setText( expanded ? tr( "Back to rows" ) : tr( "Expand preview" ) );
                        expandPreviewButton->setToolTip( expanded
                                ? tr( "Show the rows again (Esc)" )
                                : tr( "Show the whole sheet as large as the page allows" ) );
                        expandPreviewButton->setAccessibleName( expandPreviewButton->text() );
                }
                if ( expanded && expandPreviewButton && isVisible() )
                {
                        expandPreviewButton->setFocus( Qt::OtherFocusReason );
                }
        }


        bool FillView::isPreviewExpanded() const
        {
                return mPreviewExpanded;
        }


        void FillView::seedRowsFromLegacyMerge()
        {
                if ( !mModel || !mSavedMerge || mSavedMerge->keys().isEmpty() || mJobsModel.rowCount() > 0
                     || mModel->externalDataSource().isValid() || !mKioskSourcePath.isEmpty() )
                {
                        return;
                }
                QList<QMap<QString,QString>> rows;
                for ( const auto& record : mSavedMerge->selectedRecords() )
                {
                        rows.append( record );
                }
                if ( !rows.isEmpty() )
                {
                        importRows( rows, mSavedMerge->keys() );
                }
        }


        ///
        /// Show what the next job starts the counters from.  The widgets stay hidden for
        /// labels without counting variables, and the caption elides long lists.
        ///
        void FillView::updateNumberingCaption()
        {
                if ( !continueNumberingCheck || !nextValuesLabel || !resetNumberingButton )
                {
                        return;
                }

                QStringList parts;
                if ( mModel )
                {
                        const bool continued = continueNumberingCheck->isChecked();
                        for ( const auto& v : mModel->constVariables() )
                        {
                                if ( v.increment() == model::Variable::Increment::NEVER )
                                {
                                        continue;
                                }
                                const QString value = continued
                                        ? mCarryValues.value( v.name(), v.initialValue() )
                                        : v.initialValue();
                                parts.append( QStringLiteral( "%1 = %2" ).arg( v.name(), value ) );
                        }
                }

                const bool hasCounters = !parts.isEmpty();
                continueNumberingCheck->setVisible( hasCounters );
                nextValuesLabel->setVisible( hasCounters );
                resetNumberingButton->setVisible( hasCounters );
                resetNumberingButton->setEnabled( hasCounters && continueNumberingCheck->isChecked()
                                                  && !mCarryValues.isEmpty() );

                if ( !hasCounters )
                {
                        nextValuesLabel->setText( QString() );
                        nextValuesLabel->setToolTip( QString() );
                        return;
                }

                const QString full = tr( "Next: %1" ).arg( parts.join( QStringLiteral( ", " ) ) );
                nextValuesLabel->setToolTip( full );
                nextValuesLabel->setText( nextValuesLabel->fontMetrics()
                                          .elidedText( full, Qt::ElideMiddle, 200 ) );
        }


        ///
        /// "Continue numbering from the last job" toggled.
        ///
        void FillView::onContinueNumberingToggled( bool on )
        {
                if ( !on )
                {
                        // Off: the next job starts from the label's own initial values again.
                        mCarryValues.clear();
                }
                applyNumberingOverrides();
        }


        ///
        /// "Reset numbering" -- back to the label's initial values.
        ///
        void FillView::onResetNumberingClicked()
        {
                mCarryValues.clear();
                applyNumberingOverrides();
        }


        ///
        /// Check what is about to print and let the person stop: fields with no column print empty,
        /// and a barcode whose data is not valid prints blank.  Returns false when they cancel.
        ///
        bool FillView::confirmPreflight()
        {
                if ( !mModel )
                {
                        return true;
                }

                QStringList problems;

                // The kiosk operator cannot fix a mapping; the person who built the label does that.
                if ( mRibbonHosted && !mModel->sourceColumns().isEmpty() )
                {
                        QStringList names;
                        for ( const auto& b : model::FieldBindings::needingColumn( model::FieldBindings::compute( *mModel ) ) )
                        {
                                names.append( b.field );
                        }
                        // Values typed by hand into every ticked row are fine
                        QList<FillJob> ticked;
                        for ( const auto& job : checkedJobs() )
                        {
                                if ( job.quantity > 0 )
                                {
                                        ticked.append( job );   // a row with quantity 0 prints nothing
                                }
                        }
                        for ( int i = names.size() - 1; i >= 0; --i )
                        {
                                bool anyEmpty = false;
                                for ( const auto& job : ticked )
                                {
                                        anyEmpty = anyEmpty || job.values.value( names.at( i ) ).trimmed().isEmpty();
                                }
                                if ( !anyEmpty )
                                {
                                        names.removeAt( i );
                                }
                        }
                        if ( !names.isEmpty() )
                        {
                                problems.append( tr( "No column for: %1. These print empty." ).arg( names.join( QStringLiteral( ", " ) ) ) );
                        }
                }

                int nBad = 0;
                QStringList badRows;
                const QStringList fields = mJobsModel.fieldNames();
                for ( const auto& job : checkedJobs() )
                {
                        if ( job.quantity <= 0 )
                        {
                                continue;
                        }
                        FillJob single = job;
                        single.quantity = 1;   // one record is enough to look at
                        const QList<merge::Record> records = buildRecords( QList<FillJob>{ single } );
                        if ( records.isEmpty() )
                        {
                                continue;
                        }
                        for ( model::ModelObject* object : mModel->objectList() )
                        {
                                auto* barcode = dynamic_cast<model::ModelBarcodeObject*>( object );
                                if ( barcode && !barcode->isDataValidFor( records.first(), mModel->variables() ) )
                                {
                                        ++nBad;
                                        if ( badRows.size() < 5 )
                                        {
                                                QString who;
                                                for ( const QString& f : fields )
                                                {
                                                        who = job.values.value( f ).trimmed();
                                                        if ( !who.isEmpty() ) { break; }
                                                }
                                                badRows.append( who.isEmpty() ? tr( "(blank)" ) : who );
                                        }
                                        break;
                                }
                        }
                }
                if ( nBad == 1 )
                {
                        problems.append( tr( "1 row has barcode data that is not valid: %1. Its barcode prints blank." )
                                                 .arg( badRows.join( QStringLiteral( ", " ) ) ) );
                }
                else if ( nBad > 1 )
                {
                        problems.append( tr( "%1 rows have barcode data that is not valid, for example: %2. Their barcodes print blank." )
                                                 .arg( nBad ).arg( badRows.join( QStringLiteral( ", " ) ) ) );
                }

                if ( mLastPrintAt.isValid() && mJobsModel.checkedQuantity() > 0 && mLastPrintSignature == printSignature() )
                {
                        problems.append( tr( "These same %1 labels were already printed at %2." )
                                                 .arg( mJobsModel.checkedQuantity() * ( copiesSpin ? copiesSpin->value() : 1 ) )
                                                 .arg( mLastPrintAt.toString( QStringLiteral( "HH:mm" ) ) ) );
                }

                if ( problems.isEmpty() )
                {
                        return true;
                }

                QMessageBox box( QMessageBox::Warning, tr( "Check before printing" ),
                                 problems.join( QStringLiteral( "\n\n" ) ), QMessageBox::NoButton, this );
                QPushButton* printAnyway = box.addButton( tr( "Print anyway" ), QMessageBox::AcceptRole );
                QPushButton* cancel = box.addButton( tr( "Cancel" ), QMessageBox::RejectRole );
                box.setDefaultButton( cancel );
                box.setEscapeButton( cancel );
                box.exec();
                return box.clickedButton() == printAnyway;
        }


        void FillView::onPrintButtonClicked()
        {
                if ( !mModel ) return;
                if ( !ensureFreshExternalDataBeforePrint() ) return;
                if ( !confirmPreflight() ) return;

                installFillMerge();
                auto* fm = dynamic_cast<FillMerge*>( mModel->merge() );
                if ( !fm ) return;

                mBlocked = true;
                QStringList fields = mJobsModel.fieldNames();
                QList<merge::Record> records = buildRecords( checkedJobs() );
                fm->setRecords( fields, records );
                applyPrintOptions();
                mBlocked = false;

                auto printerName = destinationCombo->currentText();

                // Zebra printers: auto-route through ZPL.
                if ( ZplRenderer::isZebraPrinter( printerName ) )
                {
                        const bool sent = ZplRenderer::print( mModel, printerName, 1, true, numberingStartValues() );
                        model::Settings::setRecentPrinter( printerName );
                        if ( sent )
                        {
                                // A cancelled preview or a failed send is not a printed job
                                notePrinted( mJobsModel.checkedQuantity(), false, PrintHistory::DestinationKind::Zebra, printerName );
                        }
                        onFormChanged();
                        return;
                }

                auto printerInfo = QPrinterInfo::printerInfo( printerName );
                bool isPrinter = !printerInfo.isNull();

                if ( isPrinter )
                {
                        QPrinter printer( printerInfo, QPrinter::HighResolution );
                        printer.setColorMode( QPrinter::Color );
                        mRenderer.print( &printer );
                        model::Settings::setRecentPrinter( printerName );
                        notePrinted( mRenderer.nItems(), true, PrintHistory::DestinationKind::Printer, printerName );
                }
                else
                {
                        QPrinter printer( QPrinter::HighResolution );
                        printer.setColorMode( QPrinter::Color );
                        QString fileName = QFileDialog::getSaveFileName( this, tr("Print to file (PDF)"),
                              defaultPdf(), tr("PDF files (*.pdf);;All files (*)"), nullptr );   // asks before replacing a file
                        if ( !fileName.isEmpty() )
                        {
                                printer.setOutputFileName( fileName );
                                printer.setOutputFormat( QPrinter::PdfFormat );
                                mRenderer.print( &printer );
                                notePrinted( mRenderer.nItems(), true, PrintHistory::DestinationKind::Pdf, tr("PDF file") );
                        }
                }

                onFormChanged(); // restore preview to the current view mode
        }


        ///
        /// System print dialog
        ///
        void FillView::onSystemDialogButtonClicked()
        {
                if ( !mModel ) return;
                if ( !ensureFreshExternalDataBeforePrint() ) return;
                if ( !confirmPreflight() ) return;

                installFillMerge();
                auto* fm = dynamic_cast<FillMerge*>( mModel->merge() );
                if ( !fm ) return;

                mBlocked = true;
                fm->setRecords( mJobsModel.fieldNames(), buildRecords( checkedJobs() ) );
                applyPrintOptions();
                mBlocked = false;

                auto printerInfo = QPrinterInfo::printerInfo( destinationCombo->currentText() );
                QPrinter printer( printerInfo.isNull() ? QPrinterInfo() : printerInfo,
                                  QPrinter::HighResolution );
                printer.setColorMode( QPrinter::Color );

                QPrintDialog printDialog( &printer, this );
                printDialog.setOption( QAbstractPrintDialog::PrintToFile,        true );
                // Options this page ignores (it prints the ticked rows, with its own copies and collation) are not offered
                printDialog.setOption( QAbstractPrintDialog::PrintSelection,     false );
                printDialog.setOption( QAbstractPrintDialog::PrintPageRange,     false );
                printDialog.setOption( QAbstractPrintDialog::PrintShowPageSize,  true );
                printDialog.setOption( QAbstractPrintDialog::PrintCollateCopies, false );
                printDialog.setOption( QAbstractPrintDialog::PrintCurrentPage,   false );

                if ( printDialog.exec() == QDialog::Accepted )
                {
                        mRenderer.print( &printer );
                        notePrinted( mRenderer.nItems(), true, PrintHistory::DestinationKind::SystemDialog, printer.printerName() );
                        if ( !printer.printerName().isEmpty() )
                        {
                                model::Settings::setRecentPrinter( printer.printerName() );
                        }
                }

                onFormChanged();
        }


        ///
        /// Send to Zebra -- bypasses the Windows print spooler and sends
        /// ZPL directly to the printer via raw TCP or USB.
        ///
        void FillView::onZplButtonClicked()
        {
                if ( !mModel ) return;
                if ( !ensureFreshExternalDataBeforePrint() ) return;
                if ( !confirmPreflight() ) return;

                installFillMerge();
                auto* fm = dynamic_cast<FillMerge*>( mModel->merge() );
                if ( !fm ) return;

                mBlocked = true;
                fm->setRecords( mJobsModel.fieldNames(), buildRecords( checkedJobs() ) );
                mBlocked = false;

                auto printerName = destinationCombo->currentText();
                if ( printerName == tr("Print to file (PDF)") )
                {
                        printerName.clear();
                }

                if ( ZplRenderer::print( mModel, printerName, 1, true, numberingStartValues() ) )
                {
                        // A cancelled preview or a failed send is not a printed job
                        notePrinted( mJobsModel.checkedQuantity(), false, PrintHistory::DestinationKind::Zebra, printerName );
                }
                onFormChanged();
        }


        ///
        /// Open the local print history.  "Reprint" only loads a job's rows back into
        /// the table; it never prints anything by itself.
        ///
        void FillView::onPrintHistoryClicked()
        {
                PrintHistoryDialog dialog( this );
                QObject::connect( &dialog, &PrintHistoryDialog::reprintRequested, this,
                                  [this]( const PrintHistory::Job& job )
                {
                        // Replacing the current rows is destructive: confirm first.
                        if ( fillRowCount() > 0 )
                        {
                                const auto answer = QMessageBox::question(
                                        this, tr( "Replace rows" ),
                                        tr( "Replace the current rows with this job's %1 row(s)? "
                                            "The current rows will be lost." ).arg( job.rows.size() ),
                                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No );
                                if ( answer != QMessageBox::Yes )
                                {
                                        return;
                                }
                        }

                        // Warn when the open label is not the label the job came from, but allow it.
                        if ( mModel )
                        {
                                const QString currentName = mModel->shortName();
                                const QString currentBrand = mModel->tmplate().brand();
                                const QString currentPart  = mModel->tmplate().part();
                                const bool sameLabel = ( currentName == job.labelName )
                                        && ( currentBrand == job.brand ) && ( currentPart == job.part );
                                if ( !sameLabel )
                                {
                                        const auto answer = QMessageBox::question(
                                                this, tr( "Different label" ),
                                                tr( "This job was printed with a different label (%1 · %2). "
                                                    "Load its rows into the current label anyway?" )
                                                        .arg( job.labelName.isEmpty() ? tr( "(untitled)" ) : job.labelName )
                                                        .arg( job.brand.isEmpty() ? job.part : job.brand + " · " + job.part ),
                                                QMessageBox::Yes | QMessageBox::No, QMessageBox::No );
                                        if ( answer != QMessageBox::Yes )
                                        {
                                                return;
                                        }
                                }
                        }

                        loadJobRows( job.rows );
                        emit reprintLoaded();
                } );

                dialog.exec();
        }
        void FillView::loadDestinations( const QStringList& printers )
        {
                destinationCombo->blockSignals( true );
                destinationCombo->clear();
                for ( auto& name : printers )
                {
                        destinationCombo->addItem( QIcon::fromTheme( "glabels-print" ), name );
                }
                if ( destinationCombo->count() )
                {
                        destinationCombo->insertSeparator( destinationCombo->count() );
                }
                destinationCombo->addItem( QIcon::fromTheme( "glabels-file-new" ), tr("Print to file (PDF)") );
                destinationCombo->blockSignals( false );
        }


        QString FillView::defaultPdf()
        {
                return mModel ? ( mModel->dirPath() + "/" + mModel->shortName() + ".pdf" ) : "output.pdf";
        }


        void FillView::setDestination( const QString& printerName )
        {
                destinationCombo->blockSignals( true );
                auto info = QPrinterInfo::printerInfo( printerName );
                if ( !info.isNull() )
                {
                        destinationCombo->setCurrentText( printerName );
                }
                else
                {
                        auto def = QPrinterInfo::defaultPrinterName();
                        if ( !QPrinterInfo::printerInfo( def ).isNull() )
                        {
                                destinationCombo->setCurrentText( def );
                        }
                        else
                        {
                                destinationCombo->setCurrentIndex( 0 );
                        }
                }
                destinationCombo->blockSignals( false );
        }


        ///
        /// Collect field names (model variables + ${...} tokens).
        ///
        QStringList FillView::collectFieldNames() const
        {
                // Variables plus every ${...} the label uses: text, barcode data, image names, colors.
                return mModel ? model::FieldBindings::fieldNames( *mModel ) : QStringList();
        }


        ///
        /// Visible jobs according to the current view mode.
        ///
        QList<FillJob> FillView::visibleJobs() const
        {
                int mode = viewModeCombo->currentIndex();
                if ( mode == 0 )
                {
                        // Selected row
                        auto sel = jobsTable->selectionModel()->selectedRows();
                        QList<FillJob> out;
                        for ( const auto& idx : sel )
                        {
                                const FillJob* j = mJobsModel.jobAt( idx.row() );
                                if ( j ) out.append( *j );
                        }
                        return out;
                }
                if ( mode == 1 )
                {
                        return checkedJobs();
                }
                return mJobsModel.jobs();
        }


        ///
        /// Checked jobs.
        ///
        QList<FillJob> FillView::checkedJobs() const
        {
                QList<FillJob> out;
                for ( const auto& j : mJobsModel.jobs() )
                {
                        if ( j.doPrint ) out.append( j );
                }
                return out;
        }


        ///
        /// Build merge records (each job repeated `quantity` times).
        ///
        QList<merge::Record> FillView::buildRecords( const QList<FillJob>& jobs ) const
        {
                QList<merge::Record> records;
                QStringList fields = mJobsModel.fieldNames();
                for ( const auto& job : jobs )
                {
                        merge::Record r;
                        for ( const auto& f : fields )
                        {
                                r[f] = job.values.value( f );
                        }
                        r.setSelected( true );
                        for ( int i = 0; i < job.quantity; ++i )
                        {
                                records.append( r );
                        }
                }
                return records;
        }


        ///
        /// Install our FillMerge on the model, saving the original to restore later.
        ///
        void FillView::installFillMerge()
        {
                if ( mInstalled || !mModel )
                {
                        return;
                }

                merge::Merge* current = mModel->merge();
                if ( current )
                {
                        mSavedMerge = current->clone();
                }
                // Swapping the merge in is bookkeeping, not an edit: opening the page must not mark the label modified
                const bool wasModified = mModel->isModified();
                mModel->setMerge( new FillMerge() );
                if ( !wasModified )
                {
                        mModel->clearModified();
                }
                mInstalled = true;
        }


        ///
        /// Restore the model's original merge.
        ///
        void FillView::restoreMerge()
        {
                if ( !mInstalled || !mModel )
                {
                        mSavedMerge = nullptr;
                        mInstalled = false;
                        return;
                }
                if ( mSavedMerge )
                {
                        const bool wasModified = mModel->isModified();
                        mModel->setMerge( mSavedMerge );
                        if ( !wasModified )
                        {
                                mModel->clearModified();
                        }
                        mSavedMerge = nullptr;
                }
                mInstalled = false;
        }


        void FillView::suspendMergeForSave()
        {
                mResumeAfterSave = mInstalled;
                restoreMerge();
        }


        void FillView::resumeMergeAfterSave()
        {
                if ( mResumeAfterSave )
                {
                        mResumeAfterSave = false;
                        installFillMerge();
                        onFormChanged();
                }
        }


        ///
        /// Apply imported rows to the jobs model.
        ///
        void FillView::importRows( const QList<QMap<QString,QString>>& rows,
                                   const QStringList& header )
        {
                QList<FillJob> jobs;
                for ( const auto& row : rows )
                {
                        FillJob job;
                        job.quantity = normalizedQuantity( row.value( model::ColumnMatcher::quantityColumn( header, mJobsModel.fieldNames() ) ) );
                        const QString printValue = row.value( model::ColumnMatcher::printFlagColumn( header, mJobsModel.fieldNames() ), "1" ).trimmed().toLower();
                        job.doPrint = ( printValue != "0" && printValue != "false" && printValue != "no" );
                        for ( const auto& f : mJobsModel.fieldNames() )
                        {
                                if ( row.contains( f ) )
                                {
                                        job.values.insert( f, row.value( f ) );
                                }
                        }
                        jobs.append( job );
                }
                mJobsModel.setJobs( jobs );
                onFormChanged();
        }


        bool FillView::importFile( const QString& path, const QString& format, QString* errorOut )
        {
                mReprintHold = false;   // a new file's rows replace anything reprinted
                if ( path.isEmpty() )
                {
                        if ( errorOut ) *errorOut = tr( "File not found: %1" ).arg( path );
                        return false;
                }

                const QString effectiveFormat = format.trimmed().isEmpty()
                        ? model::ExternalDataSource::detectFileFormat( path )
                        : format.trimmed().toLower();
                const QString sheetName = ( mModel && mModel->externalDataSource().kind == model::ExternalSourceKind::File
                                            && effectiveFormat == QStringLiteral( "xlsx" ) )
                        ? mModel->externalDataSource().sheetName
                        : QString();

                QStringList header;
                QString error;
                const auto rows = readSourceRows( path, &header, effectiveFormat, sheetName, &error );
                if ( !error.isEmpty() )
                {
                        if ( errorOut ) *errorOut = error;
                        return false;
                }

                if ( mModel )
                {
                        mRedashClient.cancel();
                        mGoogleSheetsClient.cancel();

                        const model::ExternalDataSource prev = mModel->externalDataSource();
                        const QString cleanPath = QDir::cleanPath( path );
                        const bool sameFile = ( prev.kind == model::ExternalSourceKind::File
                                                && QDir::cleanPath( prev.filePath ) == cleanPath );

                        model::ExternalDataSource src;
                        if ( prev.kind == model::ExternalSourceKind::File )
                        {
                                src = prev;
                        }
                        else
                        {
                                src.columnMap          = prev.columnMap;
                                src.refreshOnOpen      = true;
                                src.refreshBeforePrint = false;
                        }
                        src.kind       = model::ExternalSourceKind::File;
                        src.filePath   = cleanPath;
                        src.fileFormat = effectiveFormat;
                        if ( effectiveFormat != QStringLiteral( "xlsx" ) )
                        {
                                src.sheetName.clear();
                        }

                        if ( !sameFile )
                        {
                                mJobsModel.clear();
                        }

                        mLastExternalSyncAt   = QDateTime::currentDateTime();
                        mLastExternalRowCount = rows.size();
                        mLastExternalError.clear();
                        mAppliedColumnMap     = src.columnMap;
                        mLoadedFilePath       = src.filePath;

                        mModel->setExternalDataSource( src );
                        mModel->setSourceData( header, rows );
                        mergeExternalRows( rows, header, src.matchKeyField );
                        updateExternalSourceBanner();
                }
                else
                {
                        importRows( rows, header );
                }
                return true;
        }


        void FillView::chooseFileSource()
        {
                if ( !mModel )
                {
                        return;
                }
                const model::ExternalDataSource& current = mModel->externalDataSource();
                QString startDir;
                if ( current.kind == model::ExternalSourceKind::File && !current.filePath.isEmpty() )
                {
                        const QFileInfo fi( current.filePath );
                        if ( fi.dir().exists() )
                        {
                                startDir = fi.dir().absolutePath();
                        }
                }
                if ( startDir.isEmpty() && !mModel->fileName().isEmpty() )
                {
                        startDir = mModel->dirPath();
                }

                // Each layout is one filter; the picked filter is matched back to its format by exact text, so a
                // translation can never make one label look like the start of another
                struct LayoutFilter { QString label; QString format; };
                const QList<LayoutFilter> layouts = {
                        { tr( "JSON files (*.json)" ),                                    QString() },
                        { tr( "JSON Lines files (*.jsonl *.ndjson)" ),                    QString() },
                        { tr( "Colon separated, names on line 1 (*.txt *.colon)" ),       QStringLiteral( "colon" ) },
                        { tr( "Colon separated, no header row (*.txt *.colon)" ),         QStringLiteral( "colon-nokeys" ) },
                        { tr( "Comma separated, no header row (*.csv *.txt)" ),           QStringLiteral( "csv-nokeys" ) },
                        { tr( "Tab separated, no header row (*.tsv *.txt *.tab)" ),       QStringLiteral( "tsv-nokeys" ) },
                };
                QStringList layoutLabels;
                for ( const auto& l : layouts )
                {
                        layoutLabels << l.label;
                }
                const QString legacyFilters = layoutLabels.join( QStringLiteral( ";;" ) );
#ifdef GLABELS_FILL_NO_XLSX
                const QString filter = tr( "CSV / TSV files (*.csv *.tsv);;" ) + legacyFilters + tr( ";;All files (*)" );
#else
                const QString filter = tr( "Data files (*.csv *.tsv *.xlsx *.json *.jsonl *.ndjson);;CSV / TSV files (*.csv *.tsv);;Excel files (*.xlsx);;" )
                        + legacyFilters + tr( ";;All files (*)" );
#endif
                QString selectedFilter;
                const QString path = QFileDialog::getOpenFileName(
                        this,
                        tr( "Choose data file" ),
                        startDir,
                        filter,
                        &selectedFilter );
                if ( path.isEmpty() )
                {
                        return;
                }

                // The filter they picked names the layout of files whose extension says nothing
                QString chosenFormat;
                for ( const auto& l : layouts )
                {
                        if ( selectedFilter == l.label )
                        {
                                chosenFormat = l.format;
                        }
                }

                QString error;
                if ( !importFile( path, chosenFormat, &error ) )
                {
                        QMessageBox::warning( this, tr( "Choose data file" ),
                                              error.isEmpty() ? tr( "Could not read %1." ).arg( path ) : error );
                }
        }


        void FillView::openExternalSourceDialog( model::ExternalSourceKind preferredKind )
        {
                if ( !mModel )
                {
                        return;
                }

                if ( preferredKind == model::ExternalSourceKind::File )
                {
                        chooseFileSource();
                        return;
                }

                datasource::ExternalDataSourceDialog dlg(
                        mModel->externalDataSource(),
                        mJobsModel.fieldNames(),
                        this,
                        preferredKind );
                if ( dlg.exec() != QDialog::Accepted )
                {
                        return;
                }

                if ( dlg.wasUnlinked() )
                {
                        onUnlinkExternalSourceClicked();
                        return;
                }

                const model::ExternalDataSource src = dlg.source();
                mModel->setExternalDataSource( src );
                mLastExternalError.clear();

                if ( dlg.hasTestedResult() )
                {
                        applyExternalFetchResult( dlg.testedResult() );
                }
                else
                {
                        refreshExternalSource();
                }
        }


        void FillView::refreshExternalSource()
        {
                onRefreshExternalSourceClicked();
        }


        void FillView::refreshImportedFile()
        {
                refreshFileSource();
        }


        void FillView::refreshFileSource()
        {
                if ( !mModel )
                {
                        return;
                }
                mReprintHold = false;
                const model::ExternalDataSource& src = mModel->externalDataSource();
                if ( src.kind != model::ExternalSourceKind::File || !src.isValid() )
                {
                        return;
                }

                mLoadedFilePath = src.filePath;   // even when it fails: no retry on every later change

                QStringList header;
                QString error;
                const auto rows = readSourceRows( src.filePath, &header, src.fileFormat, src.sheetName, &error );
                if ( !error.isEmpty() )
                {
                        mLastExternalError    = error;
                        mLastExternalSyncAt   = QDateTime();
                        mLastExternalRowCount = 0;
                        updateExternalSourceBanner();
                        return;
                }

                mLastExternalSyncAt   = QDateTime::currentDateTime();
                mLastExternalRowCount = rows.size();
                mLastExternalError.clear();

                mModel->setSourceData( header, rows );
                mAppliedColumnMap = src.columnMap;
                mergeExternalRows( rows, header, src.matchKeyField );
                updateExternalSourceBanner();
        }


        void FillView::applyExternalFetchResult( const datasource::FetchResult& result )
        {
                onExternalFetchFinished( result );
        }


        datasource::ExternalDataFetcher* FillView::activeFetcher()
        {
                if ( !mModel || !mModel->externalDataSource().isValid() )
                {
                        return nullptr;
                }
                switch ( mModel->externalDataSource().kind )
                {
                case model::ExternalSourceKind::Redash:
                        return &mRedashClient;
                case model::ExternalSourceKind::GoogleSheets:
                        return &mGoogleSheetsClient;
                case model::ExternalSourceKind::File:
                case model::ExternalSourceKind::None:
                default:
                        return nullptr;
                }
        }


        bool FillView::isExternalFetchRunning() const
        {
                return mRedashClient.isRunning() || mGoogleSheetsClient.isRunning();
        }


        void FillView::onLinkExternalSourceClicked()
        {
                openExternalSourceDialog( model::ExternalSourceKind::Redash );
        }


        void FillView::onLinkGoogleSheetsClicked()
        {
                openExternalSourceDialog( model::ExternalSourceKind::GoogleSheets );
        }


        void FillView::onRefreshExternalSourceClicked()
        {
                mReprintHold = false;   // an explicit Refresh brings the source's rows back
                if ( !mModel || !mModel->externalDataSource().isValid() )
                {
                        return;
                }
                if ( mModel->externalDataSource().kind == model::ExternalSourceKind::File )
                {
                        refreshFileSource();
                        return;
                }
                auto* fetcher = activeFetcher();
                if ( !fetcher )
                {
                        return;
                }
                fetcher->fetch( mModel->externalDataSource() );
        }


        void FillView::onUnlinkExternalSourceClicked()
        {
                mLoadedFilePath.clear();
                if ( !mModel )
                {
                        return;
                }
                const bool wasFile = ( mModel->externalDataSource().kind == model::ExternalSourceKind::File );
                mRedashClient.cancel();
                mGoogleSheetsClient.cancel();
                mLastExternalSyncAt = QDateTime();
                mLastExternalRowCount = 0;
                mLastExternalError.clear();
                mAppliedColumnMap.clear();
                mBoundFields.clear();
                if ( wasFile )
                {
                        mJobsModel.clear();
                }
                mModel->clearExternalDataSource();
                updateExternalSourceBanner();
                onFormChanged();
        }


        void FillView::onExternalSourceChanged()
        {
                updateExternalSourceBanner();

                // Undo or redo put another file source back: read that file, so the rows match the source
                if ( mModel && mModel->externalDataSource().kind == model::ExternalSourceKind::File
                     && mModel->externalDataSource().isValid()
                     && mModel->externalDataSource().filePath != mLoadedFilePath )
                {
                        refreshFileSource();
                        updateUnmappedStrip();
                        return;
                }

                // A column choice changed (in the Data panel, or by undo): fill the table again.
                if ( mModel && mModel->externalDataSource().columnMap != mAppliedColumnMap )
                {
                        reapplySourceMapping();
                }
                updateUnmappedStrip();
        }


        void FillView::onExternalFetchStarted()
        {
                mLastExternalError.clear();
                updateExternalSourceBanner();
        }


        void FillView::onExternalFetchProgress( const QString& status )
        {
                if ( mExternalStatusLabel )
                {
                        mExternalStatusLabel->setText( status );
                        mExternalStatusLabel->setStyleSheet( QString() );
                }

                // The Data panel shows the same progress, with its Refresh button disabled while busy
                if ( mModel && mExternalTitleLabel )
                {
                        emit externalStatusChanged( mExternalTitleLabel->text(), status, false, true );
                }
        }


        void FillView::onExternalFetchFinished( const datasource::FetchResult& result )
        {
                mLastExternalSyncAt = result.fetchedAt.isValid() ? result.fetchedAt : QDateTime::currentDateTime();
                mLastExternalRowCount = result.rows.size();
                mLastExternalError.clear();

                if ( !mModel )
                {
                        updateExternalSourceBanner();
                        return;
                }

                // Keep the columns and rows: the Data panel lists the columns, and choosing a different
                // column for a field fills the table again without asking the source a second time.
                // Columns are NOT turned into label variables; the person decides what each one feeds.
                mModel->setSourceData( result.headers, result.rows );

                mAppliedColumnMap = mModel->externalDataSource().columnMap;
                mergeExternalRows( result.rows, result.headers, mModel->externalDataSource().matchKeyField );
                updateExternalSourceBanner();
        }


        void FillView::onExternalFetchFailed( const QString& error )
        {
                mLastExternalError = error;
                updateExternalSourceBanner();
        }


        void FillView::mergeExternalRows( const QList<QMap<QString,QString>>& rows,
                                          const QStringList&                  header,
                                          const QString&                      matchKeySetting,
                                          bool                                reapply )
        {
                const QStringList labelFields = mJobsModel.fieldNames();

                // Map each label field to the source column that fills it: the column the person
                // chose (columnMap), else the same name, ignoring case, spaces and punctuation, so
                // SQL snake_case matches ${SKU}.  Looser matches are only suggested in the Data
                // panel and never applied here.
                const QMap<QString,QString> columnMap = mModel ? mModel->externalDataSource().columnMap
                                                               : QMap<QString,QString>();
                QMap<QString,QString> fieldToHeader;
                for ( const QString& field : labelFields )
                {
                        const model::ColumnMatch m = model::ColumnMatcher::match( field, header, columnMap );
                        if ( m.isApplied() )
                        {
                                fieldToHeader.insert( field, m.column );
                        }
                }

                // Fields we filled last time but no longer fill must be emptied; fields the person
                // types by hand (never filled from the source) are left alone.
                const QSet<QString> previouslyBound = mBoundFields;
                mBoundFields = QSet<QString>( fieldToHeader.keyBegin(), fieldToHeader.keyEnd() );

                // Special optional Qty / Print columns from the query
                QString qtyHeader;
                QString printHeader;
                for ( const QString& h : header )
                {
                        if ( qtyHeader.isEmpty() && model::ColumnMatcher::isQuantityColumn( h, labelFields ) )
                        {
                                qtyHeader = h;
                        }
                        if ( printHeader.isEmpty() && model::ColumnMatcher::isPrintFlagColumn( h, labelFields ) )
                        {
                                printHeader = h;
                        }
                }

                // Resolve match key to preserve Qty, Print, and non-source/unlocked fields across refreshes.
                QString matchField;
                if ( matchKeySetting != QStringLiteral( "__replace__" ) )
                {
                        if ( !matchKeySetting.isEmpty() && fieldToHeader.contains( matchKeySetting ) )
                        {
                                matchField = matchKeySetting;
                        }
                        else if ( matchKeySetting.isEmpty() )
                        {
                                for ( const QString& locked : mJobsModel.lockedFields() )
                                {
                                        if ( fieldToHeader.contains( locked ) )
                                        {
                                                matchField = locked;
                                                break;
                                        }
                                }
                                if ( matchField.isEmpty() )
                                {
                                        for ( const QString& f : labelFields )
                                        {
                                                if ( fieldToHeader.contains( f ) )
                                                {
                                                        matchField = f;
                                                        break;
                                                }
                                        }
                                }
                        }
                }

                QMap<QString,QList<FillJob>> existingByKey;
                if ( !matchField.isEmpty() && !mJobsModel.jobs().isEmpty() )
                {
                        for ( const auto& existing : mJobsModel.jobs() )
                        {
                                const QString keyVal = existing.values.value( matchField );
                                existingByKey[ keyVal ].append( existing );
                        }
                }

                // Same rows, new mapping: keep each row's Qty, Print and typed values by position.
                const QList<FillJob> existingJobs = mJobsModel.jobs();
                const bool keepByPosition = reapply && existingJobs.size() == rows.size();

                QList<FillJob> mergedJobs;
                mergedJobs.reserve( rows.size() );
                int rowIndex = -1;
                for ( const auto& row : rows )
                {
                        ++rowIndex;
                        FillJob job;
                        bool matchedExisting = false;

                        if ( keepByPosition )
                        {
                                job = existingJobs.at( rowIndex );
                                matchedExisting = true;
                        }
                        else if ( !matchField.isEmpty() )
                        {
                                const QString incomingKey = row.value( fieldToHeader.value( matchField ) );
                                auto it = existingByKey.find( incomingKey );
                                if ( it != existingByKey.end() && !it.value().isEmpty() )
                                {
                                        job = it.value().takeFirst();
                                        matchedExisting = true;
                                }
                        }

                        if ( !matchedExisting )
                        {
                                job.quantity = qtyHeader.isEmpty() ? 1 : normalizedQuantity( row.value( qtyHeader ) );
                                if ( !printHeader.isEmpty() )
                                {
                                        const QString pv = row.value( printHeader, QStringLiteral( "1" ) ).trimmed().toLower();
                                        job.doPrint = ( pv != QStringLiteral( "0" ) && pv != QStringLiteral( "false" ) && pv != QStringLiteral( "no" ) );
                                }
                                else
                                {
                                        job.doPrint = true;
                                }
                        }

                        for ( const QString& field : labelFields )
                        {
                                if ( fieldToHeader.contains( field ) )
                                {
                                        job.values.insert( field, row.value( fieldToHeader.value( field ) ) );
                                }
                                else if ( !job.values.contains( field ) || previouslyBound.contains( field ) )
                                {
                                        job.values.insert( field, QString() );
                                }
                        }

                        mergedJobs.append( job );
                }

                mJobsModel.setJobs( mergedJobs );
                onFormChanged();
        }


        bool FillView::ensureFreshExternalDataBeforePrint()
        {
                if ( !mModel || mReprintHold )
                {
                        return true;
                }
                const model::ExternalDataSource& src = mModel->externalDataSource();
                if ( !src.isValid() || !src.refreshBeforePrint )
                {
                        return true;
                }

                // Avoid double-fetching if the user just clicked Refresh seconds ago.
                if ( mLastExternalSyncAt.isValid()
                     && mLastExternalSyncAt.secsTo( QDateTime::currentDateTime() ) < 5 )
                {
                        return true;
                }

                auto* fetcher = activeFetcher();
                if ( !fetcher )
                {
                        return true;
                }

                bool succeeded = false;
                bool canceled = false;
                QString errorMsg;

                QEventLoop loop;
                QProgressDialog progress(
                        tr( "Refreshing latest data from %1..." ).arg( src.summaryText() ),
                        tr( "Cancel" ),
                        0, 0,
                        this );
                progress.setWindowModality( Qt::WindowModal );
                progress.setMinimumDuration( 200 );

                auto cFinish = connect( fetcher, &datasource::ExternalDataFetcher::finished, &loop,
                                        [&]( const datasource::FetchResult& ) {
                                                succeeded = true;
                                                loop.quit();
                                        } );
                auto cFail = connect( fetcher, &datasource::ExternalDataFetcher::failed, &loop,
                                      [&]( const QString& err ) {
                                              errorMsg = err;
                                              loop.quit();
                                      } );
                auto cProg = connect( fetcher, &datasource::ExternalDataFetcher::progressChanged, &progress,
                                      [&]( const QString& msg ) {
                                              progress.setLabelText( msg );
                                      } );
                auto cCancel = connect( &progress, &QProgressDialog::canceled, &loop,
                                        [&]() {
                                                canceled = true;
                                                fetcher->cancel();
                                                loop.quit();
                                        } );

                if ( !fetcher->isRunning() )
                {
                        refreshExternalSource();
                }

                // refreshExternalSource() may fail synchronously (e.g. missing credentials) before loop.exec().
                if ( fetcher->isRunning() )
                {
                        loop.exec();
                }
                else if ( !succeeded && errorMsg.isEmpty() )
                {
                        errorMsg = mLastExternalError;
                }

                disconnect( cFinish );
                disconnect( cFail );
                disconnect( cProg );
                disconnect( cCancel );
                progress.reset();

                if ( canceled )
                {
                        return false;
                }
                if ( succeeded )
                {
                        return true;
                }

                if ( mJobsModel.checkedQuantity() > 0 )
                {
                        const auto choice = QMessageBox::warning(
                                this,
                                tr( "Refresh failed" ),
                                tr( "Could not refresh latest rows from %1:\n\n%2\n\nPrint the previously loaded rows instead?" )
                                        .arg( src.summaryText(), errorMsg ),
                                QMessageBox::Yes | QMessageBox::Cancel,
                                QMessageBox::Cancel );
                        return choice == QMessageBox::Yes;
                }

                QMessageBox::warning(
                        this,
                        tr( "Refresh failed" ),
                        tr( "Could not fetch rows from %1:\n\n%2" ).arg( src.summaryText(), errorMsg ) );
                return false;
        }


        void FillView::updateExternalSourceBanner()
        {
                const bool hasSource = mModel && mModel->externalDataSource().isValid();
                const bool isFile    = hasSource && mModel->externalDataSource().kind == model::ExternalSourceKind::File;
                const bool running   = isExternalFetchRunning();

                if ( mExternalBanner )
                {
                        mExternalBanner->setVisible( hasSource );
                }
                if ( refreshExternalSourceButton )
                {
                        refreshExternalSourceButton->setEnabled( hasSource && !running );
                }
                if ( mBannerRefreshBtn )
                {
                        mBannerRefreshBtn->setEnabled( hasSource && !running );
                }
                if ( mBannerUnlinkBtn )
                {
                        mBannerUnlinkBtn->setText( isFile ? tr( "Unlink file" ) : tr( "Disconnect" ) );
                }

                if ( hasSource )
                {
                        const model::ExternalDataSource& src = mModel->externalDataSource();
                        const QString credKey = src.credentialKey();
                        const bool missingCred = !credKey.isEmpty() && !datasource::SecretStore::hasSecret( credKey );
                        mExternalTitleLabel->setText( src.summaryText() );

                        if ( running )
                        {
                                mExternalStatusLabel->setText( tr( "Refreshing..." ) );
                                mExternalStatusLabel->setStyleSheet( QString() );
                        }
                        else if ( !mLastExternalError.isEmpty() )
                        {
                                mExternalStatusLabel->setText( mLastExternalError );
                                mExternalStatusLabel->setStyleSheet( QStringLiteral( "color: #d9534f;" ) );
                        }
                        else if ( missingCred )
                        {
                                mExternalStatusLabel->setText(
                                        src.kind == model::ExternalSourceKind::GoogleSheets
                                                ? tr( "Not signed in to Google on this computer — click Settings... to sign in." )
                                                : tr( "API key not set on this computer — click Settings... to enter your key." ) );
                                mExternalStatusLabel->setStyleSheet( QString() );
                        }
                        else if ( mLastExternalSyncAt.isValid() )
                        {
                                const int nRows = mLastExternalRowCount;
                                const QString rowsText = ( nRows == 1 ? tr( "%n row", nullptr, nRows )
                                                                      : tr( "%n rows", nullptr, nRows ) );
                                if ( isFile )
                                {
                                        mExternalStatusLabel->setText(
                                                tr( "Loaded %1 · %2" )
                                                        .arg( mLastExternalSyncAt.toString( QStringLiteral( "HH:mm:ss" ) ) )
                                                        .arg( rowsText ) );
                                }
                                else
                                {
                                        mExternalStatusLabel->setText(
                                                tr( "Synced %1 · %2%3" )
                                                        .arg( mLastExternalSyncAt.toString( QStringLiteral( "HH:mm:ss" ) ) )
                                                        .arg( rowsText )
                                                        .arg( src.refreshBeforePrint
                                                                      ? tr( " · Auto-refreshes before printing" )
                                                                      : QString() ) );
                                }
                                mExternalStatusLabel->setStyleSheet( QString() );
                        }
                        else
                        {
                                // Rows can be present without a sync time (e.g. after reopening a document).
                                const int nRows = mJobsModel.rowCount();
                                mExternalStatusLabel->setText(
                                        nRows == 0 ? tr( "Not loaded yet — click Refresh." )
                                                   : tr( "Loaded · click Refresh for the latest rows." ) );
                                mExternalStatusLabel->setStyleSheet( QString() );
                        }
                }

                emit externalSourceStateChanged( hasSource, running );

                bool problem = false;
                if ( hasSource && !running )
                {
                        const QString credKey = mModel->externalDataSource().credentialKey();
                        problem = !mLastExternalError.isEmpty() ||
                                  ( !credKey.isEmpty() && !datasource::SecretStore::hasSecret( credKey ) );
                }

                emit externalStatusChanged( hasSource ? mExternalTitleLabel->text() : QString(),
                                            hasSource ? mExternalStatusLabel->text() : QString(),
                                            problem,
                                            running );
        }


} // namespace glabels
