//  PrintHistory.hpp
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


#ifndef PrintHistory_hpp
#define PrintHistory_hpp


#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>


namespace glabels
{

        ///
        /// Local print history.
        ///
        /// One JSON line per print job, appended to `print-history.jsonl` under
        /// QStandardPaths::AppLocalDataLocation.  The newest 1000 jobs (or 20 MB,
        /// whichever comes first) are kept; everything is rewritten atomically when
        /// the history is trimmed or cleared.  A "Keep a print history" setting
        /// (on by default) switches recording on and off.
        ///
        /// History is stored on this computer and contains the printed values.
        ///
        namespace PrintHistory
        {
                /// Where a job went.  Used to label the list and the details panel.
                enum class DestinationKind
                {
                        None,           // not recorded (e.g. tests, or no destination)
                        Printer,        // a physical printer
                        Pdf,            // "Print to file (PDF)"
                        Zebra,          // raw ZPL to a Zebra printer
                        SystemDialog,   // the system print dialog
                };

                /// One printed row: every field value and its quantity.
                struct Row
                {
                        int                   quantity{ 0 };
                        QMap<QString,QString> values;
                };

                /// One recorded print job.
                struct Job
                {
                        QDateTime            time;
                        QString              labelName;    // the label's short (file) name
                        QString              brand;        // template brand ("" when none)
                        QString              part;         // template part ("" when none)
                        QString              printer;      // printer name, or "PDF file"
                        DestinationKind      kind{ DestinationKind::Printer };
                        int                  nLabels{ 0 };
                        int                  startPosition{ 1 };
                        QList<Row>           rows;         // every ticked row
                };

                /// Append one job to the file (respecting the "Keep a print history" setting).
                void record( const Job& job );

                /// Read the history, newest first.  Corrupt lines are skipped.
                QList<Job> read();

                /// Remove the history file.
                void clear();

                /// The setting controls logging.  Defaults to ON.
                bool enabled();
                void setEnabled( bool enabled );

                /// Full path to the JSONL file (used by tests).
                QString filePath();
        }

}


#endif // PrintHistory_hpp