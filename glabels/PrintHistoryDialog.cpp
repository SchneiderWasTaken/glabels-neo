//  PrintHistoryDialog.cpp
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


#include "PrintHistoryDialog.hpp"

#include "model/Branding.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>


namespace glabels
{

        ///
        /// Constructor
        ///
        PrintHistoryDialog::PrintHistoryDialog( QWidget* parent )
                : QDialog( parent )
        {
                setWindowTitle( tr( "%1 - Print history" ).arg( model::Branding::DISPLAY_NAME ) );
                setMinimumSize( 760, 460 );

                auto* layout = new QVBoxLayout( this );
                layout->setSpacing( 10 );

                mNoteLabel = new QLabel( this );
                mNoteLabel->setWordWrap( true );
                mNoteLabel->setProperty( "role", QStringLiteral( "caption" ) );
                mNoteLabel->setText(
                        tr( "Print history is stored on this computer and contains the values that "
                            "were printed." ) + "  " +
                        tr( "Reprint only loads a job's rows back into the Fill table; it never "
                            "prints by itself." ) );
                layout->addWidget( mNoteLabel );

                auto* split = new QHBoxLayout();
                split->setSpacing( 10 );

                mList = new QListWidget( this );
                mList->setMinimumWidth( 320 );
                mDetails = new QTableWidget( this );
                mDetails->setColumnCount( 2 );
                mDetails->setHorizontalHeaderLabels( { tr( "Quantity" ), tr( "Values" ) } );
                mDetails->horizontalHeader()->setStretchLastSection( true );
                mDetails->verticalHeader()->setVisible( false );
                mDetails->setEditTriggers( QAbstractItemView::NoEditTriggers );
                mDetails->setSelectionBehavior( QAbstractItemView::SelectRows );

                split->addWidget( mList, 1 );
                split->addWidget( mDetails, 2 );
                layout->addLayout( split, 1 );

                mKeepCheck = new QCheckBox( tr( "Keep a print history" ), this );
                mKeepCheck->setChecked( PrintHistory::enabled() );
                layout->addWidget( mKeepCheck );

                auto* buttons = new QDialogButtonBox( this );
                mReprintButton = buttons->addButton( tr( "&Reprint..." ), QDialogButtonBox::ActionRole );
                mClearButton   = buttons->addButton( tr( "Clear &history..." ), QDialogButtonBox::DestructiveRole );
                mCloseButton   = buttons->addButton( QDialogButtonBox::Close );
                layout->addWidget( buttons );

                mReprintButton->setEnabled( false );
                mClearButton->setEnabled( false );

                connect( mList, &QListWidget::currentItemChanged, this, &PrintHistoryDialog::onSelectionChanged );
                connect( mReprintButton, &QPushButton::clicked, this, &PrintHistoryDialog::onReprintClicked );
                connect( mClearButton,   &QPushButton::clicked, this, &PrintHistoryDialog::onClearClicked );
                connect( mCloseButton,   &QPushButton::clicked, this, &QDialog::reject );
                connect( mKeepCheck,     &QCheckBox::toggled,   this, &PrintHistoryDialog::onKeepToggled );

                populateList();
        }


        const PrintHistory::Job* PrintHistoryDialog::selectedJob() const
        {
                const int row = mList->currentRow();
                if ( row < 0 || row >= mJobs.size() )
                {
                        return nullptr;
                }
                return &mJobs.at( row );
        }


        QString PrintHistoryDialog::kindLabel( PrintHistory::DestinationKind kind ) const
        {
                switch ( kind )
                {
                case PrintHistory::DestinationKind::Pdf:         return tr( "PDF file" );
                case PrintHistory::DestinationKind::Zebra:       return tr( "Zebra" );
                case PrintHistory::DestinationKind::SystemDialog: return tr( "System dialog" );
                case PrintHistory::DestinationKind::Printer:
                default:                                          return tr( "Printer" );
                }
        }


        void PrintHistoryDialog::populateList()
        {
                mJobs = PrintHistory::read();
                mList->clear();

                if ( mJobs.isEmpty() )
                {
                        auto* item = new QListWidgetItem( tr( "No print jobs yet." ), mList );
                        item->setFlags( Qt::NoItemFlags );
                }
                else
                {
                        for ( const auto& job : mJobs )
                        {
                                const QString printer = job.printer.isEmpty() ? kindLabel( job.kind ) : job.printer;
                                const QString line = tr( "%1  ·  %2  ·  %3  ·  %4 labels" )
                                                             .arg( QLocale().toString( job.time, QLocale::ShortFormat ) )
                                                             .arg( job.labelName.isEmpty() ? tr( "(untitled)" ) : job.labelName )
                                                             .arg( printer )
                                                             .arg( job.nLabels );
                                new QListWidgetItem( line, mList );
                        }
                }

                mClearButton->setEnabled( !mJobs.isEmpty() );
                showDetails( PrintHistory::Job() );
        }


        void PrintHistoryDialog::onSelectionChanged()
        {
                const PrintHistory::Job* job = selectedJob();
                mReprintButton->setEnabled( job != nullptr );
                if ( job )
                {
                        showDetails( *job );
                }
        }


        void PrintHistoryDialog::showDetails( const PrintHistory::Job& job )
        {
                mDetails->clearContents();
                mDetails->setRowCount( 0 );

                mDetails->setRowCount( job.rows.size() );
                for ( int i = 0; i < job.rows.size(); ++i )
                {
                        const auto& row = job.rows.at( i );
                        auto* qty = new QTableWidgetItem( QString::number( row.quantity ) );
                        qty->setTextAlignment( Qt::AlignRight | Qt::AlignVCenter );
                        mDetails->setItem( i, 0, qty );

                        QStringList parts;
                        for ( auto it = row.values.constBegin(); it != row.values.constEnd(); ++it )
                        {
                                if ( !it.value().trimmed().isEmpty() )
                                {
                                        parts.append( it.key() + QStringLiteral( ": " ) + it.value() );
                                }
                        }
                        auto* vals = new QTableWidgetItem( parts.join( QStringLiteral( "    " ) ) );
                        mDetails->setItem( i, 1, vals );
                }
                mDetails->resizeColumnsToContents();
        }


        void PrintHistoryDialog::onReprintClicked()
        {
                const PrintHistory::Job* job = selectedJob();
                if ( !job )
                {
                        return;
                }
                emit reprintRequested( *job );
                accept();
        }


        void PrintHistoryDialog::onClearClicked()
        {
                const auto answer = QMessageBox::question(
                        this, tr( "Clear print history" ),
                        tr( "Remove every print job from this computer's print history? "
                            "This cannot be undone." ),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No );
                if ( answer != QMessageBox::Yes )
                {
                        return;
                }
                PrintHistory::clear();
                populateList();
        }


        void PrintHistoryDialog::onKeepToggled( bool on )
        {
                PrintHistory::setEnabled( on );
        }

}