//  FillView.hpp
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

#ifndef FillView_hpp
#define FillView_hpp


#include "FillJobModel.hpp"
#include "FillMerge.hpp"
#include "PrintHistory.hpp"

#include "datasource/GoogleSheetsClient.hpp"
#include "datasource/RedashClient.hpp"

#include "ui_FillView.h"

#include "model/ExternalDataSource.hpp"
#include "model/Model.hpp"
#include "model/PageRenderer.hpp"
#include "merge/Merge.hpp"

#include <QDateTime>
#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>


class QComboBox;
class QFrame;
class QHBoxLayout;
class QKeyEvent;
class QLabel;
class QSpinBox;
class QLineEdit;
class QPushButton;
class QToolButton;
class QCheckBox;


namespace glabels
{


        ///
        /// Fill View Widget
        ///
        /// An interactive fill-and-print page.  The left side is a table of
        /// "fill jobs" -- one row per batch -- with a Quantity column, a
        /// Print checkbox column, and one column per label field (model
        /// variables and ${...} placeholders discovered in the label text).
        /// The right side is a live sheet preview that reflects the
        /// selected view mode (selected row / checked rows / all rows).
        ///
        /// CSV and Excel (.xlsx) import/export round-trip the jobs table.
        ///
        class FillView : public QWidget, public Ui_FillView
        {
                Q_OBJECT


                /////////////////////////////////
                // Life Cycle
                /////////////////////////////////
        public:
                FillView( QWidget *parent = nullptr );
                virtual ~FillView();


                /////////////////////////////////
                // Public methods
                /////////////////////////////////
        public:
                void setModel( model::Model* model );

                // Kiosk mode: pre-fill locked columns from an Excel/CSV source
                // and make those columns read-only.  Empty path = disabled.
                void setKioskSource( const QString& path, const QStringList& lockedFields );

                /// When true (hosted inside MainWindow as the Print tab's page), row/IO/output
                /// actions live on the ribbon instead of inline toolbars.
                /// Defaults to false so standalone glabels-fill kiosk keeps its inline controls.
                void setRibbonHosted( bool hosted );
                bool isRibbonHosted() const;

                // External data source actions (mirrored on the Print tab ribbon)
                QToolButton* linkExternalSourceButton{ nullptr };
                QToolButton* linkGoogleSheetsButton{ nullptr };
                QToolButton* refreshExternalSourceButton{ nullptr };

                // "Print history..." footer button (standalone kiosk).  The ribbon-hosted
                // designer has its own button in the Print > Output group; both open the
                // same dialog through onPrintHistoryClicked().
                QPushButton* printHistoryButton{ nullptr };

                // Print-time "Continue numbering from the last job" option (Fill footer
                // row, next to "Start at position").  Created in code, not in the .ui.
                // Only shown for labels that actually have counting variables.
                QCheckBox*   continueNumberingCheck{ nullptr };
                QLabel*      nextValuesLabel{ nullptr };
                QPushButton* resetNumberingButton{ nullptr };

                // Print options (the footer's second row): every option of the old Print page.
                // Copies repeats the whole job; collation and groups only matter with more than
                // one copy.  Defaults are today's Fill behaviour: 1 copy, collated, contiguous.
                // Runtime only, like the old page: nothing is saved.
                QSpinBox*    copiesSpin{ nullptr };
                QComboBox*   collateCombo{ nullptr };      // 0 = collated, 1 = uncollated
                QComboBox*   groupsCombo{ nullptr };       // 0 = contiguous, 1 = each group on a new page
                QCheckBox*   printOutlinesCheck{ nullptr };
                QCheckBox*   printCropMarksCheck{ nullptr };
                QCheckBox*   printReverseCheck{ nullptr };

                // "Expand preview" in the Sheet preview header: the preview takes the page's
                // full width (rows hidden), "Back to rows" or Esc returns.
                QToolButton* expandPreviewButton{ nullptr };
                QToolButton* fullScreenPreviewButton{ nullptr };

                // The page's own Print button (ribbon-hosted page): where the eye ends up after the print options
                QPushButton* pagePrintButton{ nullptr };

                /// The sheet as it will print, in a large resizable window with its own page selector.
                void showFullScreenPreview();
                void setPreviewExpanded( bool expanded );
                bool isPreviewExpanded() const;

                /// The renderer behind the preview and every print path (read-only, for tests).
                const model::PageRenderer& renderer() const { return mRenderer; }

                /// Name -> value overrides the next job starts its counting variables
                /// (Increment other than NEVER) from: where the previous job ended
                /// while "Continue numbering from the last job" is on.  Empty when
                /// the option is off or nothing was carried yet -- the label's own
                /// initial values then apply.  Runtime only, never saved.
                QMap<QString,QString> numberingStartValues() const;

                // Check / uncheck the Print flag on every fill job.  These act on
                // ALL rows, including rows hidden by the row filter: a hidden,
                // checked row still prints.
                void checkAllRows();
                void uncheckAllRows();

                // Show only rows whose cells contain `text` (case-insensitive, any
                // column).  Empty text shows every row.  Filtering only changes
                // which rows are visible; it never changes a row's checked state,
                // quantity, or the print summary.
                void setRowFilter( const QString& text );
                QString rowFilter() const;

                // Number of fill rows currently staged in the jobs table.
                int fillRowCount() const;

                /// What the ticked rows would print (not the start position): two equal signatures in a row
                /// mean the same labels are about to be printed twice.
                QByteArray printSignature() const;

                /// A job was sent to a printer: remember it and, on sheet labels, move Start at position
                /// past the labels just used.  When `kind`/`printerName` are given, the job is
                /// also added to the local print history.
                void notePrinted( int nLabels, bool onSheets,
                                  PrintHistory::DestinationKind kind = PrintHistory::DestinationKind::None,
                                  const QString& printerName = QString() );

                /// Replace the current fill rows with a past job's rows (for reprint), all
                /// Print-checked.  Does not print anything.
                void loadJobRows( const QList<PrintHistory::Row>& rows );

                void openExternalSourceDialog(
                        model::ExternalSourceKind preferredKind = model::ExternalSourceKind::Redash );
                void chooseFileSource();
                bool importFile( const QString& path,
                                 const QString& format = QString(),
                                 QString*       errorOut = nullptr );
                void refreshExternalSource();

                /// Re-read the linked File source and update the table's rows.
                void refreshImportedFile();

                void applyExternalFetchResult( const datasource::FetchResult& result );
                datasource::RedashClient* redashClient() { return &mRedashClient; }
                datasource::GoogleSheetsClient* googleSheetsClient() { return &mGoogleSheetsClient; }

        signals:
                void printAvailabilityChanged( bool canPrint );

                /// The number of rows in the table may have changed (File > Export rows ...).
                void fillRowCountChanged( int rowCount );
                void externalSourceStateChanged( bool hasSource, bool isRefreshing );

                /// Source name and sync status, for the Data panel.  isError: status is a problem.
                void externalStatusChanged( const QString& title, const QString& status, bool isError, bool isBusy );

                /// The strip asking for column choices was clicked: show the Data panel.
                void mapColumnsRequested();

                /// A past job's rows were loaded for reprint: switch to the Fill page.
                void reprintLoaded();


                /////////////////////////////////
                // Slots
                /////////////////////////////////
        private slots:
                void onAvailablePrintersChanged( QStringList printers );
                void onModelChanged();
                void onFormChanged();
                void updateView();

                void onAddRowClicked();
                void onRemoveRowClicked();
                void onClearClicked();

                void onImportCsvClicked();
                void onImportExcelClicked();
                void onExportCsvClicked();
                void onExportExcelClicked();

                void onViewModeChanged();
                void onSelectionChanged();
                void onJobsDataChanged();

                void onPrintButtonClicked();
                void onSystemDialogButtonClicked();
                void onZplButtonClicked();
                void onPrintHistoryClicked();

                void onContinueNumberingToggled( bool on );
                void onResetNumberingClicked();

                void onLinkExternalSourceClicked();
                void onLinkGoogleSheetsClicked();
                void onRefreshExternalSourceClicked();
                void onUnlinkExternalSourceClicked();
                void onExternalSourceChanged();
                void onExternalFetchStarted();
                void onExternalFetchProgress( const QString& status );
                void onExternalFetchFinished( const glabels::datasource::FetchResult& result );
                void onExternalFetchFailed( const QString& error );


                /////////////////////////////////
                // Protected (page visibility)
                /////////////////////////////////
        protected:
                void showEvent( QShowEvent* event ) override;
                void hideEvent( QHideEvent* event ) override;
                void keyPressEvent( QKeyEvent* event ) override;   // Esc leaves the expanded preview


                /////////////////////////////////
                // Private methods
                /////////////////////////////////
        private:
                void loadDestinations( const QStringList& printers );
                QString defaultPdf();
                void setDestination( const QString& printerName );

                QStringList collectFieldNames() const;
                void refreshFields();

                // Read all rows from a CSV, TSV, or .xlsx file.
                QList<QMap<QString,QString>> readSourceRows( const QString& path,
                                                             QStringList*   headerOut = nullptr,
                                                             const QString& format = QString(),
                                                             const QString& sheetName = QString(),
                                                             QString*       errorOut = nullptr ) const;

                QList<FillJob> visibleJobs() const;
                QList<merge::Record> buildRecords( const QList<FillJob>& jobs ) const;
                QList<FillJob> checkedJobs() const;
                bool confirmPreflight();

                void installFillMerge();
                void restoreMerge();

        public:
                /// The Fill merge stands in for the label's own merge while this page is open.  Saving must write the
                /// label's real merge, so the window calls these around a save: the real one is put back, then the Fill
                /// merge returns.
                void suspendMergeForSave();
                void resumeMergeAfterSave();

        private:

                void applyNumberingOverrides();
                void updateNumberingCaption();

                /// Copies, collation, groups, start position, outlines, crop marks, reverse
                /// into mRenderer (preview and every print path).
                void applyPrintOptions();
                QWidget* createPrintOptionsRow();

                /// A label from the old Merge page (a merge with keys, no rows yet): bring its
                /// selected records in as rows so it prints from here.
                void seedRowsFromLegacyMerge();

                void importRows( const QList<QMap<QString,QString>>& rows,
                                 const QStringList& header );
                void mergeExternalRows( const QList<QMap<QString,QString>>& rows,
                                        const QStringList&                  header,
                                        const QString&                      matchKeySetting,
                                        bool                                reapply = false );
                void reapplySourceMapping();
                void refreshFileSource();
                void applyRowFilter();
                void publishFillRows();
                void updateUnmappedStrip();
                bool ensureFreshExternalDataBeforePrint();
                void updateExternalSourceBanner();
                datasource::ExternalDataFetcher* activeFetcher();
                bool isExternalFetchRunning() const;
                QList<QMap<QString,QString>> exportRows( QStringList* headerOut = nullptr ) const;


                /////////////////////////////////
                // Private Data
                /////////////////////////////////
        private:
                model::Model*                  mModel{ nullptr };
                model::PageRenderer            mRenderer;
                FillJobModel                   mJobsModel;
                FillMerge                      mFillMerge;
                datasource::RedashClient       mRedashClient;
                datasource::GoogleSheetsClient mGoogleSheetsClient;

                QString                  mKioskSourcePath;
                QStringList              mKioskLockedFields;

                QFrame*                  mExternalBanner{ nullptr };
                QLabel*                  mExternalTitleLabel{ nullptr };
                QLabel*                  mExternalStatusLabel{ nullptr };
                QPushButton*             mBannerRefreshBtn{ nullptr };
                QPushButton*             mBannerConfigureBtn{ nullptr };
                QPushButton*             mBannerUnlinkBtn{ nullptr };

                QLineEdit*               mFilterEdit{ nullptr };
                QToolButton*             mFilterClearButton{ nullptr };
                QLabel*                  mFilterCountLabel{ nullptr };

                QWidget*                 mRowsPane{ nullptr };
                QWidget*                 mPreviewCard{ nullptr };
                QHBoxLayout*             mMiddleRow{ nullptr };
                bool                     mPreviewExpanded{ false };

                QFrame*                  mUnmappedStrip{ nullptr };
                QLabel*                  mUnmappedLabel{ nullptr };
                QPushButton*             mUnmappedBtn{ nullptr };
                // Reprinted rows are on the table: the linked source (kept) must not refresh over them until the
                // person presses Refresh
                bool                     mReprintHold{ false };
                // The file the table's rows were last read from; if the label's File source changes under us
                // (undo, redo) the rows are read again so table and source never disagree
                QString                  mLoadedFilePath;
                QByteArray               mLastPrintSignature;
                QDateTime                mLastPrintAt;
                QMap<QString,QString>    mAppliedColumnMap;
                QSet<QString>            mBoundFields;

                // Where the counting variables ended in the previous job on this open
                // label ("Continue numbering from the last job").  Runtime only, never
                // saved, and the model's own initial values are never modified.
                QMap<QString,QString>    mCarryValues;

                QDateTime                mLastExternalSyncAt;
                int                      mLastExternalRowCount{ 0 };
                QString                  mLastExternalError;
                bool                     mExternalAutoLoaded{ false };

                // The merge the model had before we took over (restored on hide).
                merge::Merge*            mSavedMerge{ nullptr };
                bool                     mBlocked{ false };
                bool                     mInstalled{ false };
                bool                     mResumeAfterSave{ false };
                bool                     mRibbonHosted{ false };
        };


}


#endif // FillView_hpp
