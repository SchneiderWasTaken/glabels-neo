//  LayoutAssertions.hpp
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

#ifndef LayoutAssertions_hpp
#define LayoutAssertions_hpp


///
/// Reusable layout-geometry harness: walk a top-level widget shown offscreen at a
/// given size and collect every layout violation, so later UI work cannot silently
/// overflow the Content panel, a dialog or the main window.
///
/// Checks (all violations are collected, not just the first):
///
///   1. every visible widget's geometry lies inside its parent's rect -- and, for
///      widgets inside a scroll area that may not scroll horizontally, inside the
///      scroll area's viewport;
///   2. QLabel / QPushButton / QToolButton / QCheckBox text is not clipped:
///      width >= fontMetrics().horizontalAdvance(text) + padding, unless the widget
///      opts out with the boolean dynamic property "elides" (it elides on purpose);
///   3. no QAbstractScrollArea shows a horizontal scrollbar unless allow-listed;
///   4. sibling widgets managed by the same box/grid layout do not overlap.
///
/// Known, documented violations can be listed in LayoutAuditOptions::allowList so a
/// test stays green while the list stays visible in the test output: every allow
/// entry that matches a real violation is printed with a "known" prefix.
///
/// Allow-list entry syntax (all case-sensitive):
///
///   "ClassName"            any widget of that class ("QScrollArea", "QWidget")
///   "ClassName[name]"       objectName() or accessibleName() equals "name"
///   "ClassName{text}"       the widget's visible text contains "text"
///

#include <QAbstractScrollArea>
#include <QApplication>
#include <QBoxLayout>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QFontMetrics>
#include <QGridLayout>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QPushButton>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QTextDocument>
#include <QToolButton>
#include <QWidget>

#include <QtTest/QtTest>


namespace glabels
{
        namespace layouttest
        {

                ///
                /// Options of one audit
                ///
                struct LayoutAuditOptions
                {
                        /// Scroll areas allowed to scroll horizontally (see entry syntax above)
                        QStringList allowHorizontalScrollFor;

                        /// Known violations: reported (printed) but not failures
                        QStringList allowList;
                };


                namespace detail
                {
                        inline QString stripMnemonics( const QString& text )
                        {
                                QString out;
                                out.reserve( text.size() );
                                for ( int i = 0; i < text.size(); ++i )
                                {
                                        if ( text.at( i ) == QLatin1Char( '&' ) )
                                        {
                                                if ( i + 1 < text.size() && text.at( i + 1 ) == QLatin1Char( '&' ) )
                                                {
                                                        out += QLatin1Char( '&' );
                                                        ++i;
                                                }
                                                continue;
                                        }
                                        out += text.at( i );
                                }
                                return out;
                        }


                        inline QString widgetId( const QWidget* w )
                        {
                                QString id = QString::fromLatin1( w->metaObject()->className() );
                                const QString name = !w->objectName().isEmpty() ? w->objectName()
                                                     : !w->accessibleName().isEmpty() ? w->accessibleName()
                                                                                      : QString();
                                if ( !name.isEmpty() )
                                {
                                        id += QStringLiteral( "[%1]" ).arg( name );
                                }
                                return id;
                        }


                        inline QString describe( const QWidget* w, const QString& text = QString() )
                        {
                                QString d = widgetId( w );
                                if ( !text.isEmpty() )
                                {
                                        d += QStringLiteral( " '%1'" ).arg( text );
                                }
                                d += QStringLiteral( " %1x%2@(%3,%4)" ).arg( w->width() ).arg( w->height() )
                                                                            .arg( w->x() ).arg( w->y() );
                                if ( const QWidget* p = w->parentWidget() )
                                {
                                        d += QStringLiteral( " in %1 %2x%3" ).arg( widgetId( p ) )
                                                                              .arg( p->width() ).arg( p->height() );
                                }
                                return d;
                        }


                        inline bool matchesAllowEntry( const QString& entry, const QWidget* w, const QString& text )
                        {
                                QString className = entry;
                                QString wantName;
                                QString wantText;
                                if ( const int open = entry.indexOf( QLatin1Char( '[' ) );
                                     open >= 0 && entry.endsWith( QLatin1Char( ']' ) ) )
                                {
                                        className = entry.left( open );
                                        wantName = entry.mid( open + 1, entry.size() - open - 2 );
                                }
                                else if ( const int open = entry.indexOf( QLatin1Char( '{' ) );
                                          open >= 0 && entry.endsWith( QLatin1Char( '}' ) ) )
                                {
                                        className = entry.left( open );
                                        wantText = entry.mid( open + 1, entry.size() - open - 2 );
                                }
                                if ( !w->inherits( className.toUtf8().constData() ) )
                                {
                                        return false;
                                }
                                if ( !wantName.isEmpty() )
                                {
                                        return w->objectName() == wantName || w->accessibleName() == wantName;
                                }
                                if ( !wantText.isEmpty() )
                                {
                                        return text.contains( wantText, Qt::CaseInsensitive );
                                }
                                return true;
                        }


                        inline bool mayScrollHorizontally( const QAbstractScrollArea* area, const LayoutAuditOptions& options )
                        {
                                for ( const QString& entry : options.allowHorizontalScrollFor )
                                {
                                        if ( matchesAllowEntry( entry, area, QString() ) )
                                        {
                                                return true;
                                        }
                                }
                                return false;
                        }


                        /// Padding a style needs around the text so it is not clipped
                        inline int textPadding( const QWidget* w )
                        {
                                const QStyle* style = w->style();
                                int pad = w->contentsMargins().left() + w->contentsMargins().right();
                                if ( const auto* button = qobject_cast<const QAbstractButton*>( w ) )
                                {
                                        pad += 2 * qMax( style->pixelMetric( QStyle::PM_ButtonMargin, nullptr, w ), 4 ) + 2;
                                        if ( !button->icon().isNull() )
                                        {
                                                pad += button->icon().actualSize( QSize( 16, 16 ) ).width() + 4;
                                        }
                                        if ( const auto* push = qobject_cast<const QPushButton*>( w ); push && push->menu() )
                                        {
                                                pad += style->pixelMetric( QStyle::PM_MenuButtonIndicator, nullptr, w ) + 4;
                                        }
                                }
                                else if ( const auto* check = qobject_cast<const QCheckBox*>( w ) )
                                {
                                        pad += style->pixelMetric( QStyle::PM_IndicatorWidth, nullptr, w )
                                               + qMax( style->pixelMetric( QStyle::PM_CheckBoxLabelSpacing, nullptr, w ), 4 ) + 2;
                                        if ( !check->icon().isNull() )
                                        {
                                                pad += check->icon().actualSize( QSize( 16, 16 ) ).width() + 4;
                                        }
                                }
                                return pad;
                        }


                        inline void addViolation( QStringList& violations, QStringList& known, const LayoutAuditOptions& options,
                                                 const QString& kind, const QWidget* w, const QString& text, const QString& detail )
                        {
                                const QString line = QStringLiteral( "%1: %2 — %3" ).arg( kind, describe( w, text ), detail );
                                for ( const QString& entry : options.allowList )
                                {
                                        if ( matchesAllowEntry( entry, w, text ) )
                                        {
                                                known << QStringLiteral( "known (%1): %2" ).arg( entry, line );
                                                return;
                                        }
                                }
                                violations << line;
                        }
                }


                ///
                /// Audit `topLevel` shown offscreen at `size`.  Returns the violations that are
                /// NOT allow-listed; allow-listed ("known") ones are printed with a "known" prefix.
                ///
                inline QStringList auditLayout( QWidget* topLevel, const QSize& size, const LayoutAuditOptions& options = {} )
                {
                        using namespace detail;

                        topLevel->resize( size );
                        if ( !topLevel->isVisible() )
                        {
                                topLevel->show();
                        }
                        QCoreApplication::processEvents();
                        QCoreApplication::sendPostedEvents( nullptr, QEvent::LayoutRequest );
                        QCoreApplication::processEvents();

                        QStringList violations;
                        QStringList known;

                        const QList<QWidget*> all = topLevel->findChildren<QWidget*>();

                        // ---- 1. containment (parent rect, and the viewport of scroll areas) ----
                        for ( QWidget* w : all )
                        {
                                QWidget* p = w->parentWidget();
                                if ( !p || !w->isVisibleTo( topLevel ) )
                                {
                                        continue;
                                }

                                // The inner widget of a scroll area is checked against the viewport,
                                // and only horizontally: it is taller whenever scrolling is possible.
                                if ( QScrollArea* area = qobject_cast<QScrollArea*>( p->parentWidget() ) )
                                {
                                        if ( area->viewport() == p && area->widget() == w )
                                        {
                                                if ( !mayScrollHorizontally( area, options ) && w->width() > p->width() + 1 )
                                                {
                                                        addViolation( violations, known, options, QStringLiteral( "wider-than-viewport" ),
                                                                      w, QString(), QStringLiteral( "body %1px vs viewport %2px" )
                                                                                          .arg( w->width() ).arg( p->width() ) );
                                                }
                                                continue;   // a scrollable body may exceed the viewport rect
                                        }
                                }

                                if ( w->x() < -1 || w->y() < -1
                                     || w->x() + w->width() > p->width() + 1
                                     || w->y() + w->height() > p->height() + 1 )
                                {
                                        addViolation( violations, known, options, QStringLiteral( "outside-parent" ),
                                                      w, QString(), QStringLiteral( "parent rect is %1x%2" ).arg( p->width() ).arg( p->height() ) );
                                }

                                // Anything below a not-allowed scroll area must fit the visible viewport
                                for ( QWidget* a = p; a; a = a->parentWidget() )
                                {
                                        auto* area = qobject_cast<QScrollArea*>( a );
                                        if ( !area || !area->widget() )
                                        {
                                                continue;
                                        }
                                        bool insideBody = false;
                                        for ( QWidget* q = p; q; q = q->parentWidget() )
                                        {
                                                if ( q == area->widget() )
                                                {
                                                        insideBody = true;
                                                        break;
                                                }
                                        }
                                        if ( !insideBody || mayScrollHorizontally( area, options ) )
                                        {
                                                continue;
                                        }
                                        int x = 0;
                                        for ( QWidget* q = w; q && q != area->widget(); q = q->parentWidget() )
                                        {
                                                x += q->x();
                                        }
                                        if ( x < -1 || x + w->width() > area->viewport()->width() + 1 )
                                        {
                                                addViolation( violations, known, options, QStringLiteral( "outside-viewport" ),
                                                              w, QString(), QStringLiteral( "needs %1px at x %2, viewport %3px" )
                                                                                .arg( x + w->width() ).arg( x ).arg( area->viewport()->width() ) );
                                        }
                                        break;
                                }
                        }

                        // ---- 2. text that does not fit its widget ----
                        for ( QWidget* w : all )
                        {
                                if ( !w->isVisibleTo( topLevel ) )
                                {
                                        continue;
                                }
                                QString text;
                                if ( const auto* label = qobject_cast<QLabel*>( w ) )
                                {
                                        if ( label->wordWrap() )
                                        {
                                                continue;   // wraps to more lines instead of clipping
                                        }
                                        text = label->text();
                                }
                                else if ( const auto* button = qobject_cast<QPushButton*>( w ) )
                                {
                                        text = button->text();
                                }
                                else if ( const auto* tool = qobject_cast<QToolButton*>( w ) )
                                {
                                        text = tool->text();
                                }
                                else if ( const auto* check = qobject_cast<QCheckBox*>( w ) )
                                {
                                        text = check->text();
                                }
                                else
                                {
                                        continue;
                                }
                                if ( text.isEmpty() || Qt::mightBeRichText( text ) || w->property( "elides" ).toBool() )
                                {
                                        continue;
                                }
                                text = stripMnemonics( text );
                                const QFontMetrics fm( w->fontMetrics() );
                                const int needed = fm.horizontalAdvance( text ) + textPadding( w );
                                if ( w->width() + 1 < needed )
                                {
                                        addViolation( violations, known, options, QStringLiteral( "text-clipped" ),
                                                      w, text, QStringLiteral( "needs %1px, has %2px" ).arg( needed ).arg( w->width() ) );
                                }
                        }

                        // ---- 3. horizontal scrollbars ----
                        const QList<QAbstractScrollArea*> areas = topLevel->findChildren<QAbstractScrollArea*>();
                        for ( QAbstractScrollArea* area : areas )
                        {
                                if ( !area->isVisibleTo( topLevel ) )
                                {
                                        continue;
                                }
                                QScrollBar* hsb = area->horizontalScrollBar();
                                if ( hsb->isVisibleTo( topLevel ) && hsb->maximum() > 0 && !mayScrollHorizontally( area, options ) )
                                {
                                        addViolation( violations, known, options, QStringLiteral( "h-scrollbar" ),
                                                      area, QString(), QStringLiteral( "scroll range %1px" ).arg( hsb->maximum() ) );
                                }
                        }

                        // ---- 4. overlapping siblings in the same layout ----
                        for ( QWidget* w : all )
                        {
                                if ( !w->isVisibleTo( topLevel ) )
                                {
                                        continue;
                                }
                                const QLayout* l = w->layout();
                                if ( !l )
                                {
                                        continue;
                                }
                                if ( !qobject_cast<const QBoxLayout*>( l ) && !qobject_cast<const QGridLayout*>( l ) )
                                {
                                        continue;
                                }
                                QList<QWidget*> items;
                                for ( int i = 0; i < l->count(); ++i )
                                {
                                        if ( QWidget* c = l->itemAt( i )->widget() )
                                        {
                                                if ( c->isVisibleTo( topLevel ) )
                                                {
                                                        items << c;
                                                }
                                        }
                                }
                                for ( int i = 0; i < items.size(); ++i )
                                {
                                        for ( int j = i + 1; j < items.size(); ++j )
                                        {
                                                if ( items[i]->geometry().adjusted( 1, 1, -1, -1 )
                                                     .intersects( items[j]->geometry().adjusted( 1, 1, -1, -1 ) ) )
                                                {
                                                        addViolation( violations, known, options, QStringLiteral( "overlap" ),
                                                                      items[i], QString(),
                                                                      QStringLiteral( "overlaps %1" ).arg( describe( items[j] ) ) );
                                                }
                                        }
                                }
                        }

                        for ( const QString& line : known )
                        {
                                qInfo() << "[layout-audit]" << line;
                        }
                        return violations;
                }


                ///
                /// auditLayout() plus a QtTest assertion that fails with ALL violations in the message
                ///
                inline void verifyLayout( QWidget* topLevel, const QSize& size, const LayoutAuditOptions& options = {} )
                {
                        const QStringList violations = auditLayout( topLevel, size, options );
                        QVERIFY2( violations.isEmpty(),
                                  QStringLiteral( "%1 layout violation(s) in %2 (size %3x%4):\n%5" )
                                          .arg( violations.size() )
                                          .arg( detail::widgetId( topLevel ) )
                                          .arg( size.width() ).arg( size.height() )
                                          .arg( violations.join( QStringLiteral( "\n" ) ) )
                                          .toUtf8().constData() );
                }

        }
}

#endif // LayoutAssertions_hpp
