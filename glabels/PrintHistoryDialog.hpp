//  PrintHistoryDialog.hpp
//
//  Copyright (C) 2026  gLabels Neo contributors
//
//  This file is part of gLabels Neo.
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


#ifndef PrintHistoryDialog_hpp
#define PrintHistoryDialog_hpp


#include "PrintHistory.hpp"

#include <QDialog>


class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTableWidget;


namespace glabels
{

        ///
        /// "Print history" dialog.
        ///
        /// Left: a list of past print jobs (newest first) with time, label, printer and
        /// label count.  Right: a details table of that job's rows and quantities.
        /// Buttons "Reprint...", "Clear history..." (with confirm) and "Close", plus a
        /// "Keep a print history" checkbox.
        ///
        /// "Reprint" only loads the job's rows and returns the chosen job to the caller;
        /// it never sends anything to a printer by itself.
        ///
        class PrintHistoryDialog : public QDialog
        {
                Q_OBJECT


                /////////////////////////////////
                // Life Cycle
                /////////////////////////////////
        public:
                explicit PrintHistoryDialog( QWidget* parent = nullptr );


                /////////////////////////////////
                // Result
                /////////////////////////////////
        public:
                /// The job the person chose to reprint, or nullptr when the dialog was
                /// closed without reprinting.
                const PrintHistory::Job* selectedJob() const;


                /////////////////////////////////
                // Signals
                /////////////////////////////////
        signals:
                /// A reprint was requested for this job.
                void reprintRequested( const PrintHistory::Job& job );


                /////////////////////////////////
                // Slots
                /////////////////////////////////
        private slots:
                void onSelectionChanged();
                void onReprintClicked();
                void onClearClicked();
                void onKeepToggled( bool on );


                /////////////////////////////////
                // Private
                /////////////////////////////////
        private:
                void populateList();
                void showDetails( const PrintHistory::Job& job );
                QString kindLabel( PrintHistory::DestinationKind kind ) const;

                QList<PrintHistory::Job> mJobs;

                QLabel*       mNoteLabel;
                QListWidget*  mList;
                QTableWidget* mDetails;
                QCheckBox*    mKeepCheck;
                QPushButton*  mReprintButton;
                QPushButton*  mClearButton;
                QPushButton*  mCloseButton;
        };

}


#endif // PrintHistoryDialog_hpp