//  PrintHistory.cpp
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


#include "PrintHistory.hpp"

#include "model/Settings.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>


namespace glabels
{

        namespace
        {
                const int   MAX_JOBS       = 1000;
                const qint64 MAX_BYTES      = 20 * 1024 * 1024;

                QString kindString( PrintHistory::DestinationKind kind )
                {
                        switch ( kind )
                        {
                        case PrintHistory::DestinationKind::Pdf:
                                return QStringLiteral( "pdf" );
                        case PrintHistory::DestinationKind::Zebra:
                                return QStringLiteral( "zebra" );
                        case PrintHistory::DestinationKind::SystemDialog:
                                return QStringLiteral( "system dialog" );
                        case PrintHistory::DestinationKind::Printer:
                        default:
                                return QStringLiteral( "printer" );
                        }
                }

                PrintHistory::DestinationKind kindFromString( const QString& s )
                {
                        if ( s == QStringLiteral( "pdf" ) )          return PrintHistory::DestinationKind::Pdf;
                        if ( s == QStringLiteral( "zebra" ) )        return PrintHistory::DestinationKind::Zebra;
                        if ( s == QStringLiteral( "system dialog" ) ) return PrintHistory::DestinationKind::SystemDialog;
                        return PrintHistory::DestinationKind::Printer;
                }

                // Prune `jobs` (newest first) to the cap, return true when anything was removed.
                bool trim( QList<PrintHistory::Job>& jobs )
                {
                        const int orig = jobs.size();
                        if ( orig > MAX_JOBS )
                        {
                                jobs = jobs.mid( 0, MAX_JOBS );
                        }
                        qint64 bytes = 0;
                        int keep = 0;
                        for ( const auto& job : jobs )
                        {
                                // A rough upper bound on the serialized size; cheap and monotonic.
                                const qint64 rough = 512 + job.labelName.size() + job.brand.size()
                                        + job.part.size() + job.printer.size()
                                        + 128 * job.rows.size();
                                if ( bytes + rough > MAX_BYTES )
                                {
                                        break;
                                }
                                bytes += rough;
                                ++keep;
                        }
                        if ( keep < jobs.size() )
                        {
                                jobs = jobs.mid( 0, keep );
                        }
                        return jobs.size() != orig;
                }

                QJsonObject rowToJson( const PrintHistory::Row& row )
                {
                        QJsonObject o;
                        o.insert( QStringLiteral( "quantity" ), row.quantity );
                        QJsonObject vals;
                        for ( auto it = row.values.constBegin(); it != row.values.constEnd(); ++it )
                        {
                                vals.insert( it.key(), it.value() );
                        }
                        o.insert( QStringLiteral( "values" ), vals );
                        return o;
                }

                QJsonObject jobToJson( const PrintHistory::Job& job )
                {
                        QJsonObject o;
                        o.insert( QStringLiteral( "time" ), job.time.toString( Qt::ISODate ) );
                        o.insert( QStringLiteral( "label" ), job.labelName );
                        o.insert( QStringLiteral( "brand" ), job.brand );
                        o.insert( QStringLiteral( "part" ), job.part );
                        o.insert( QStringLiteral( "printer" ), job.printer );
                        o.insert( QStringLiteral( "kind" ), kindString( job.kind ) );
                        o.insert( QStringLiteral( "nLabels" ), job.nLabels );
                        o.insert( QStringLiteral( "startPosition" ), job.startPosition );
                        QJsonArray rows;
                        for ( const auto& row : job.rows )
                        {
                                rows.append( rowToJson( row ) );
                        }
                        o.insert( QStringLiteral( "rows" ), rows );
                        return o;
                }

                PrintHistory::Job jobFromJson( const QJsonObject& o )
                {
                        PrintHistory::Job job;
                        job.time = QDateTime::fromString( o.value( QStringLiteral( "time" ) ).toString(), Qt::ISODate );
                        job.labelName = o.value( QStringLiteral( "label" ) ).toString();
                        job.brand = o.value( QStringLiteral( "brand" ) ).toString();
                        job.part = o.value( QStringLiteral( "part" ) ).toString();
                        job.printer = o.value( QStringLiteral( "printer" ) ).toString();
                        job.kind = kindFromString( o.value( QStringLiteral( "kind" ) ).toString() );
                        job.nLabels = o.value( QStringLiteral( "nLabels" ) ).toInt();
                        job.startPosition = o.value( QStringLiteral( "startPosition" ) ).toInt( 1 );
                        const QJsonArray rows = o.value( QStringLiteral( "rows" ) ).toArray();
                        for ( const auto& rv : rows )
                        {
                                const QJsonObject ro = rv.toObject();
                                PrintHistory::Row row;
                                row.quantity = ro.value( QStringLiteral( "quantity" ) ).toInt();
                                const QJsonObject vals = ro.value( QStringLiteral( "values" ) ).toObject();
                                for ( auto it = vals.constBegin(); it != vals.constEnd(); ++it )
                                {
                                        row.values.insert( it.key(), it.value().toString() );
                                }
                                job.rows.append( row );
                        }
                        return job;
                }
        }


        QString PrintHistory::filePath()
        {
                const QString dir = QStandardPaths::writableLocation( QStandardPaths::AppLocalDataLocation );
                return dir + QStringLiteral( "/print-history.jsonl" );
        }


        bool PrintHistory::enabled()
        {
                return model::Settings::keepPrintHistory();
        }


        void PrintHistory::setEnabled( bool enabled )
        {
                model::Settings::setKeepPrintHistory( enabled );
        }


        QList<PrintHistory::Job> PrintHistory::read()
        {
                QList<Job> jobs;
                QFile file( filePath() );
                if ( !file.exists() )
                {
                        return jobs;
                }
                if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
                {
                        return jobs;
                }

                QTextStream in( &file );
                while ( !in.atEnd() )
                {
                        const QString line = in.readLine().trimmed();
                        if ( line.isEmpty() )
                        {
                                continue;
                        }

                        QJsonParseError err;
                        const QJsonDocument doc = QJsonDocument::fromJson( line.toUtf8(), &err );
                        if ( err.error != QJsonParseError::NoError || !doc.isObject() )
                        {
                                // A corrupt line is skipped; the rest of the file still loads.
                                continue;
                        }
                        jobs.append( jobFromJson( doc.object() ) );
                }

                return jobs;
        }


        void PrintHistory::record( const Job& job )
        {
                if ( !enabled() )
                {
                        return;
                }

                // Newest first: prepend the new job to what is on disk.
                QList<Job> jobs = read();
                jobs.prepend( job );
                trim( jobs );

                const QString dir = QFileInfo( filePath() ).absolutePath();
                QDir().mkpath( dir );

                QSaveFile file( filePath() );
                if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) )
                {
                        return;
                }

                QTextStream out( &file );
                for ( const auto& j : jobs )
                {
                        out << QString::fromUtf8( QJsonDocument( jobToJson( j ) ).toJson( QJsonDocument::Compact ) )
                            << '\n';
                }
                file.commit();
        }


        void PrintHistory::clear()
        {
                QFile::remove( filePath() );
        }

}