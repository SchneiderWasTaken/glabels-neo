//  ContentPanel.cpp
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


#include "ContentPanel.hpp"

#include "RibbonDropButton.hpp"
#include "theme/Theme.hpp"

#include "model/ColumnMatcher.hpp"
#include "model/FieldBinding.hpp"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QMenu>
#include <QPixmap>
#include <QCheckBox>
#include <QComboBox>
#include <QDrag>
#include <QEvent>
#include <QFileInfo>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>


namespace glabels::ribbon
{

        namespace
        {
                enum EditorPageIndex
                {
                        PAGE_EMPTY   = 0,
                        PAGE_TEXT    = 1,
                        PAGE_BARCODE = 2,
                        PAGE_IMAGE   = 3,
                        PAGE_SHAPE   = 4,
                        PAGE_LINE    = 5
                };

                /// "1 row" / "24 rows"
                QString rowsText( int n )
                {
                        return n == 1 ? QObject::tr( "1 row" ) : QObject::tr( "%1 rows" ).arg( n );
                }

                /// "1 label field has no column yet" / "3 label fields have no column yet"
                QString needsColumnText( int n )
                {
                        return n == 1 ? QObject::tr( "1 label field has no column yet" )
                                      : QObject::tr( "%1 label fields have no column yet" ).arg( n );
                }

                enum TabIndex
                {
                        TAB_OBJECT = 0,
                        TAB_DATA   = 1
                };

                /// Draggable, double-clickable field/variable row: grip + mono ${key} chip + preview value.
                class FieldChipRow : public QWidget
                {
                public:
                        FieldChipRow( const QString& key,
                                      const QString& previewValue,
                                      std::function<void( const QString& )> onActivate,
                                      QWidget* parent = nullptr )
                                : QWidget( parent )
                                , mKey( key )
                                , mPreviewValue( previewValue )
                                , mOnActivate( std::move( onActivate ) )
                        {
                                setFixedHeight( 34 );
                                setCursor( Qt::OpenHandCursor );
                                setAttribute( Qt::WA_Hover, true );
                                setToolTip( QObject::tr( "Double-click or drag to insert ${%1}" ).arg( key ) );
                        }

                protected:
                        void enterEvent( QEnterEvent* e ) override { mHovered = true; update(); QWidget::enterEvent( e ); }
                        void leaveEvent( QEvent* e ) override      { mHovered = false; update(); QWidget::leaveEvent( e ); }

                        void mousePressEvent( QMouseEvent* event ) override
                        {
                                if ( event->button() == Qt::LeftButton )
                                {
                                        mDragStart = event->pos();
                                }
                                QWidget::mousePressEvent( event );
                        }

                        void mouseMoveEvent( QMouseEvent* event ) override
                        {
                                if ( ( event->buttons() & Qt::LeftButton ) &&
                                     ( event->pos() - mDragStart ).manhattanLength() >= QApplication::startDragDistance() )
                                {
                                        auto* drag = new QDrag( this );
                                        auto* mime = new QMimeData();
                                        mime->setText( QStringLiteral( "${%1}" ).arg( mKey ) );
                                        drag->setMimeData( mime );
                                        drag->exec( Qt::CopyAction );
                                        return;
                                }
                                QWidget::mouseMoveEvent( event );
                        }

                        void mouseDoubleClickEvent( QMouseEvent* event ) override
                        {
                                if ( event->button() == Qt::LeftButton && mOnActivate )
                                {
                                        mOnActivate( mKey );
                                        event->accept();
                                        return;
                                }
                                QWidget::mouseDoubleClickEvent( event );
                        }

                        void paintEvent( QPaintEvent* ) override
                        {
                                QPainter p( this );
                                p.setRenderHint( QPainter::Antialiasing, true );

                                const auto& th  = theme::Theme::instance();
                                const auto& pal = th.palette();

                                if ( mHovered )
                                {
                                        p.fillRect( rect(), pal.hover );
                                }

                                // 6-dot grip indicator
                                p.setPen( Qt::NoPen );
                                p.setBrush( pal.ink3 );
                                for ( int row = 0; row < 3; ++row )
                                {
                                        const int dy = 11 + row * 5;
                                        p.drawEllipse( QPoint( 16, dy ), 1, 1 );
                                        p.drawEllipse( QPoint( 21, dy ), 1, 1 );
                                }

                                // Mono chip "${key}"
                                const QString token = QStringLiteral( "${%1}" ).arg( mKey );
                                const QFont mono = th.monoFont( 12 );
                                const QFontMetrics fmMono( mono );
                                const int chipW = qMin( fmMono.horizontalAdvance( token ) + 14, width() - 100 );
                                const QRectF chipRect( 32, ( height() - 22 ) / 2.0, chipW, 22 );
                                p.setBrush( pal.tint );
                                p.drawRoundedRect( chipRect, 6.0, 6.0 );

                                p.setFont( mono );
                                p.setPen( pal.accent );
                                p.drawText( chipRect, Qt::AlignCenter,
                                            fmMono.elidedText( token, Qt::ElideRight, chipW - 8 ) );

                                // Value preview on right
                                if ( !mPreviewValue.isEmpty() )
                                {
                                        const QFont ui = th.uiFont( 12, 400 );
                                        const QFontMetrics fmUi( ui );
                                        const int valX = static_cast<int>( chipRect.right() ) + 8;
                                        const int valW = qMax( 0, width() - valX - 16 );
                                        p.setFont( ui );
                                        p.setPen( pal.ink2 );
                                        p.drawText( QRect( valX, 0, valW, height() ),
                                                    Qt::AlignVCenter | Qt::AlignRight,
                                                    fmUi.elidedText( mPreviewValue, Qt::ElideRight, valW ) );
                                }

                                // Bottom hairline
                                p.setPen( pal.line );
                                p.drawLine( 0, height() - 1, width(), height() - 1 );
                        }

                private:
                        QString                               mKey;
                        QString                               mPreviewValue;
                        std::function<void( const QString& )> mOnActivate;
                        QPoint                                mDragStart;
                        bool                                  mHovered{ false };
                };


                /// A column of the linked data source: name, a sample value and where it is used.
                /// Drag it onto the label (a new text object, or the object under the pointer), or
                /// double-click to put it into the selected object.
                class ColumnChipRow : public QWidget
                {
                public:
                        ColumnChipRow( const QString& name,
                                       const QString& sample,
                                       const QString& useText,
                                       bool           isUsed,
                                       bool           draggable,
                                       std::function<void( const QString& )> onActivate,
                                       QWidget* parent = nullptr )
                                : QWidget( parent )
                                , mName( name )
                                , mSample( sample )
                                , mUseText( useText )
                                , mIsUsed( isUsed )
                                , mDraggable( draggable )
                                , mOnActivate( std::move( onActivate ) )
                        {
                                setFixedHeight( 44 );
                                setAttribute( Qt::WA_Hover, true );
                                // Rows with nothing to do (Qty, Print) are not worth a Tab stop
                                setFocusPolicy( draggable ? Qt::StrongFocus : Qt::NoFocus );
                                if ( mDraggable )
                                {
                                        setCursor( Qt::OpenHandCursor );
                                        // The full status ("Not on label", "Fills ${price}"...) rides along:
                                        // the card may elide it when very tight, the tooltip never does
                                        setToolTip( QObject::tr( "Drag onto the label, or double-click to insert ${%1}\n%2" )
                                                       .arg( name, useText ) );
                                }
                                else
                                {
                                        setToolTip( useText );
                                }
                                setAccessibleName( sample.isEmpty() ? QObject::tr( "Column %1, %2" ).arg( name, useText )
                                                                  : QObject::tr( "Column %1, sample %2, %3" ).arg( name, sample, useText ) );
                        }

                        /// Called by the right-click menu's "Add to label as new text".
                        void setAddNewHandler( std::function<void( const QString& )> handler )
                        {
                                mOnAddNew = std::move( handler );
                        }

                protected:
                        void enterEvent( QEnterEvent* e ) override { mHovered = true; update(); QWidget::enterEvent( e ); }
                        void leaveEvent( QEvent* e ) override      { mHovered = false; update(); QWidget::leaveEvent( e ); }

                        void contextMenuEvent( QContextMenuEvent* event ) override
                        {
                                if ( !mDraggable )
                                {
                                        return;
                                }
                                QMenu menu( this );
                                if ( mOnAddNew )
                                {
                                        menu.addAction( QObject::tr( "Add to label as new text" ), [this]() { mOnAddNew( mName ); } );
                                }
                                if ( mOnActivate )
                                {
                                        menu.addAction( QObject::tr( "Insert into selected object" ), [this]() { mOnActivate( mName ); } );
                                }
                                menu.addAction( QObject::tr( "Copy ${%1}" ).arg( mName ),
                                                [this]() { QApplication::clipboard()->setText( QStringLiteral( "${%1}" ).arg( mName ) ); } );
                                menu.exec( event->globalPos() );
                        }

                        void keyPressEvent( QKeyEvent* event ) override
                        {
                                if ( event->key() == Qt::Key_Down || event->key() == Qt::Key_Up )
                                {
                                        focusNextPrevChild( event->key() == Qt::Key_Down );
                                        return;
                                }
                                if ( mDraggable && mOnActivate &&
                                     ( event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ) )
                                {
                                        mOnActivate( mName );
                                        return;
                                }
                                QWidget::keyPressEvent( event );
                        }

                        void mousePressEvent( QMouseEvent* event ) override
                        {
                                if ( event->button() == Qt::LeftButton )
                                {
                                        mDragStart = event->pos();
                                }
                                QWidget::mousePressEvent( event );
                        }

                        void mouseMoveEvent( QMouseEvent* event ) override
                        {
                                if ( mDraggable && ( event->buttons() & Qt::LeftButton ) &&
                                     ( event->pos() - mDragStart ).manhattanLength() >= QApplication::startDragDistance() )
                                {
                                        auto* drag = new QDrag( this );
                                        auto* mime = new QMimeData();
                                        mime->setData( ContentPanel::columnMimeType(), mName.toUtf8() );
                                        mime->setText( QStringLiteral( "${%1}" ).arg( mName ) );
                                        drag->setMimeData( mime );

                                        // A pill with the token follows the pointer
                                        const auto& th  = theme::Theme::instance();
                                        const QString token = QStringLiteral( "${%1}" ).arg( mName );
                                        const QFont font = th.monoFont( 12 );
                                        const QFontMetrics fm( font );
                                        const QSize size( fm.horizontalAdvance( token ) + 20, fm.height() + 10 );
                                        const qreal dpr = devicePixelRatioF();
                                        QPixmap pill( size * dpr );
                                        pill.setDevicePixelRatio( dpr );
                                        pill.fill( Qt::transparent );
                                        {
                                                QPainter pp( &pill );
                                                pp.setRenderHint( QPainter::Antialiasing, true );
                                                pp.setPen( Qt::NoPen );
                                                pp.setBrush( th.palette().accent );
                                                pp.drawRoundedRect( QRectF( QPointF( 0, 0 ), QSizeF( size ) ), 8, 8 );
                                                pp.setFont( font );
                                                pp.setPen( Qt::white );
                                                pp.drawText( QRect( QPoint( 0, 0 ), size ), Qt::AlignCenter, token );
                                        }
                                        drag->setPixmap( pill );
                                        drag->setHotSpot( QPoint( size.width() / 2, size.height() / 2 ) );

                                        drag->exec( Qt::CopyAction );
                                        return;
                                }
                                QWidget::mouseMoveEvent( event );
                        }

                        void mouseDoubleClickEvent( QMouseEvent* event ) override
                        {
                                if ( mDraggable && event->button() == Qt::LeftButton && mOnActivate )
                                {
                                        mOnActivate( mName );
                                        event->accept();
                                        return;
                                }
                                QWidget::mouseDoubleClickEvent( event );
                        }

                        void paintEvent( QPaintEvent* ) override
                        {
                                QPainter p( this );
                                p.setRenderHint( QPainter::Antialiasing, true );

                                const auto& th  = theme::Theme::instance();
                                const auto& pal = th.palette();

                                if ( mHovered || hasFocus() )
                                {
                                        p.fillRect( rect(), pal.hover );
                                }

                                // 6-dot grip indicator
                                if ( mDraggable )
                                {
                                        p.setPen( Qt::NoPen );
                                        p.setBrush( pal.ink3 );
                                        for ( int row = 0; row < 3; ++row )
                                        {
                                                const int dy = 16 + row * 5;
                                                p.drawEllipse( QPoint( 16, dy ), 1, 1 );
                                                p.drawEllipse( QPoint( 21, dy ), 1, 1 );
                                        }
                                }

                                // The card layout is a pure function of the width: the status keeps
                                // its full text, or moves to a small pill on the sample line
                                const QFont nameFont   = th.uiFont( 12, 600 );
                                const QFont statusFont = th.uiFont( 11, 500 );
                                const QFont sampleFont = th.uiFont( 11, 400 );
                                const ColumnCardLayout card = layoutColumnCard( width(), mName, mSample, mUseText,
                                                                                nameFont, statusFont, sampleFont );

                                // Column name (long names elide with an ellipsis)
                                p.setFont( nameFont );
                                p.setPen( pal.ink );
                                p.drawText( card.nameRect, Qt::AlignVCenter | Qt::AlignLeft, card.nameText );

                                // Sample value
                                if ( !card.sampleText.isEmpty() )
                                {
                                        p.setFont( sampleFont );
                                        p.setPen( pal.ink2 );
                                        p.drawText( card.sampleRect, Qt::AlignVCenter | Qt::AlignLeft, card.sampleText );
                                }

                                // Use text: accent when the label uses the column, muted otherwise
                                if ( card.drawPill )
                                {
                                        p.setPen( Qt::NoPen );
                                        p.setBrush( pal.tint );
                                        p.drawRoundedRect( QRectF( card.statusRect ), 8.0, 8.0 );
                                }
                                p.setFont( statusFont );
                                p.setPen( mIsUsed ? pal.accent : pal.ink2 );
                                p.drawText( card.statusRect.adjusted( card.drawPill ? 8 : 0, 0, card.drawPill ? -8 : 0, 0 ),
                                            Qt::AlignVCenter | ( card.drawPill ? Qt::AlignHCenter : Qt::AlignRight ),
                                            card.statusText );

                                // Bottom hairline
                                p.setPen( pal.line );
                                p.drawLine( 0, height() - 1, width(), height() - 1 );
                        }

                private:
                        QString                               mName;
                        QString                               mSample;
                        QString                               mUseText;
                        bool                                  mIsUsed{ false };
                        bool                                  mDraggable{ true };
                        std::function<void( const QString& )> mOnActivate;
                        std::function<void( const QString& )> mOnAddNew;
                        QPoint                                mDragStart;
                        bool                                  mHovered{ false };
                };


                /// Stacked widget whose sizeHint tracks the current page rather than the tallest page,
                /// so the Data section sits right beneath the empty/shape captions without a tall gap.
                class FitStackedWidget : public QStackedWidget
                {
                public:
                        using QStackedWidget::QStackedWidget;

                        QSize sizeHint() const override
                        {
                                return currentWidget() ? currentWidget()->sizeHint() : QStackedWidget::sizeHint();
                        }

                        QSize minimumSizeHint() const override
                        {
                                return currentWidget() ? currentWidget()->minimumSizeHint() : QStackedWidget::minimumSizeHint();
                        }
                };


                ///
                /// The scroll body of the Content panel.  Its minimum width stays 0 whatever
                /// the rows inside need, so the QScrollArea can always fit it to the viewport:
                /// a row that cannot shrink clips inside itself instead of pushing every
                /// column card out of sight (bug: the card status "Not on label" was cut
                /// to "Not on" when the body grew wider than the panel).
                ///
                class FitWidthBody : public QWidget
                {
                public:
                        using QWidget::QWidget;

                        QSize minimumSizeHint() const override
                        {
                                QSize s = QWidget::minimumSizeHint();
                                s.setWidth( 0 );
                                return s;
                        }
                };


                ///
                /// A container inside the scroll body.  Qt computes a layout's
                /// height-for-width at its sizeHint WIDTH (see QLayout::totalSizeHint),
                /// which is the widest row's width -- wider than the fixed 300px panel.
                /// The container then reports (and is given) less height than its rows
                /// really need at the panel width, and they squeeze and overlap.  Clamping
                /// the hint to the width the panel really gives, and recomputing the
                /// height at that width, keeps the hint honest.
                ///
                class FitWidthWidget : public QWidget
                {
                public:
                        explicit FitWidthWidget( int maxWidth, QWidget* parent = nullptr )
                                : QWidget( parent )
                                , mMaxWidth( maxWidth )
                        {
                        }

                        QSize sizeHint() const override
                        {
                                QSize s = QWidget::sizeHint();
                                const int w = qMin( s.width(), mMaxWidth );
                                if ( s.width() != w && layout() && layout()->hasHeightForWidth() )
                                {
                                        s = QSize( w, layout()->totalHeightForWidth( w ) );
                                }
                                s.setWidth( w );
                                return s;
                        }

                        QSize minimumSizeHint() const override
                        {
                                QSize s = QWidget::minimumSizeHint();
                                s.setWidth( 0 );
                                return s;
                        }

                private:
                        int mMaxWidth;
                };


                ///
                /// A horizontal row of controls that continues on the next line when the fixed
                /// 300px panel is too narrow for all of them (longer labels, bigger fonts), so
                /// no control is ever cut off on the right.  The ContentPanel's viewport clamps
                /// its body to the panel width; this row reflows instead of overflowing.
                ///
                class WrappingRow : public QWidget
                {
                public:
                        explicit WrappingRow( QWidget* parent = nullptr )
                                : QWidget( parent )
                        {
                                QSizePolicy p = sizePolicy();
                                p.setHeightForWidth( true );
                                setSizePolicy( p );
                        }

                        void setWidgets( const QList<QWidget*>& widgets )
                        {
                                mWidgets = widgets;
                                for ( QWidget* w : widgets )
                                {
                                        w->setParent( this );
                                }
                                relayout();
                                updateGeometry();
                        }

                        QSize sizeHint() const override
                        {
                                return layoutSize( width() > 0 ? width() : theme::Metrics::contentPanel - 32 );
                        }

                        QSize minimumSizeHint() const override
                        {
                                QSize s( 0, 0 );
                                for ( QWidget* w : mWidgets )
                                {
                                        s.setWidth( qMax( s.width(), w->minimumSizeHint().width() ) );
                                        s.setHeight( qMax( s.height(), w->minimumSizeHint().height() ) );
                                }
                                return s;
                        }

                        bool hasHeightForWidth() const override
                        {
                                return true;
                        }

                        int heightForWidth( int w ) const override
                        {
                                return layoutSize( w ).height();
                        }

                protected:
                        bool event( QEvent* e ) override
                        {
                                if ( e->type() == QEvent::LayoutRequest )
                                {
                                        // A child's size hint changed (text, font): re-position
                                        relayout();
                                        updateGeometry();
                                        return true;
                                }
                                return QWidget::event( e );
                        }

                        void resizeEvent( QResizeEvent* ) override
                        {
                                relayout();
                        }

                private:
                        QSize layoutSize( int w ) const
                        {
                                const int spacing = 8;
                                int x = 0, y = 0, rowH = 0;
                                for ( QWidget* c : mWidgets )
                                {
                                        if ( c->isHidden() )
                                        {
                                                continue;
                                        }
                                        const int cw = qMin( c->sizeHint().width(), w );
                                        const int ch = c->sizeHint().height();
                                        if ( x > 0 && x + cw > w )
                                        {
                                                x = 0;
                                                y += rowH + spacing;
                                                rowH = 0;
                                        }
                                        x += cw + spacing;
                                        rowH = qMax( rowH, ch );
                                }
                                return QSize( w, y + rowH );
                        }

                        void relayout()
                        {
                                const int spacing = 8;
                                const int w = width();
                                if ( w <= 0 )
                                {
                                        return;
                                }
                                int x = 0, y = 0, rowH = 0;
                                for ( QWidget* c : mWidgets )
                                {
                                        if ( c->isHidden() )
                                        {
                                                continue;
                                        }
                                        const int cw = qMin( c->sizeHint().width(), w );
                                        const int ch = c->sizeHint().height();
                                        if ( x > 0 && x + cw > w )
                                        {
                                                x = 0;
                                                y += rowH + spacing;
                                                rowH = 0;
                                        }
                                        c->setGeometry( x, y, cw, ch );
                                        x += cw + spacing;
                                        rowH = qMax( rowH, ch );
                                }
                                const int needed = y + rowH;
                                if ( needed > height() )
                                {
                                        // The wrapped rows need more room than the parent layout
                                        // gave (it may have worked with a stale heightForWidth):
                                        // ask for exactly this much
                                        setMinimumHeight( needed );
                                }
                                else if ( minimumHeight() != 0 )
                                {
                                        setMinimumHeight( 0 );
                                        updateGeometry();
                                }
                        }

                        QList<QWidget*> mWidgets;
                };


                QWidget* makeSectionHeader( const QString& title,
                                            QLabel**       rightLabelOut,
                                            int            height,
                                            bool           mutedTitle,
                                            QWidget*       parent )
                {
                        auto* hdr = new QWidget( parent );
                        hdr->setFixedHeight( height );
                        hdr->setProperty( "role", QStringLiteral( "contentPanelHeader" ) );

                        auto* hl = new QHBoxLayout( hdr );
                        hl->setContentsMargins( 16, 0, 16, 0 );
                        hl->setSpacing( 8 );

                        auto* titleLbl = new QLabel( title, hdr );
                        titleLbl->setProperty( "role", mutedTitle ? QStringLiteral( "caption" )
                                                                  : QStringLiteral( "cardTitle" ) );
                        hl->addWidget( titleLbl, 0 );
                        hl->addStretch( 1 );

                        if ( rightLabelOut )
                        {
                                auto* rightLbl = new QLabel( hdr );
                                rightLbl->setProperty( "role", QStringLiteral( "caption" ) );
                                // The right caption (a file name, a row count) must never push the
                                // header wider than the panel: cap it, elide at setText() time
                                rightLbl->setMaximumWidth( 140 );
                                rightLbl->setProperty( "elides", true );
                                hl->addWidget( rightLbl, 0 );
                                *rightLabelOut = rightLbl;
                        }
                        return hdr;
                }
        }


        ColumnCardLayout layoutColumnCard( int            width,
                                           const QString& name,
                                           const QString& sample,
                                           const QString& useText,
                                           const QFont&   nameFont,
                                           const QFont&   statusFont,
                                           const QFont&   sampleFont )
        {
                ColumnCardLayout card;

                const int left  = 32;   // grip indicator
                const int right = 16;
                const int gap   = 8;
                const int avail = qMax( 0, width - left - right );
                const int floor = qMin( 80, avail );   // the least the name keeps on the top line

                const QFontMetrics fmName( nameFont );
                const QFontMetrics fmStatus( statusFont );
                const QFontMetrics fmSample( sampleFont );

                const int statusW = fmStatus.horizontalAdvance( useText ) + 4;

                if ( statusW + gap + floor <= avail )
                {
                        // One line: name left, status right, sample under the name.
                        // The status keeps its full width; only the name ever elides.
                        const int sw = qMin( statusW, avail );
                        card.statusText = sw < statusW
                                          ? fmStatus.elidedText( useText, Qt::ElideRight, qMax( 0, sw - 4 ) )
                                          : useText;
                        card.statusRect = QRect( width - right - sw, 4, sw, 20 );
                        const int nw = qMax( 0, avail - sw - gap );
                        card.nameText = fmName.elidedText( name, Qt::ElideRight, nw );
                        card.nameRect = QRect( left, 4, nw, 20 );
                        card.sampleText = sample.isEmpty() ? QString()
                                                           : fmSample.elidedText( sample, Qt::ElideRight, avail );
                        card.sampleRect = QRect( left, 24, avail, 16 );
                }
                else
                {
                        // Two lines: the status becomes a small pill on the sample line so it is
                        // never truncated to fit the name; the name keeps the whole top line.
                        // Only a status wider than the card itself ends in an ellipsis.
                        card.statusOnSecondLine = true;
                        card.drawPill = true;
                        const int pillW = qMin( statusW + 16, avail );
                        card.statusText = pillW < statusW
                                          ? fmStatus.elidedText( useText, Qt::ElideRight, qMax( 0, pillW - 16 ) )
                                          : useText;
                        card.statusRect = QRect( width - right - pillW, 24, pillW, 16 );
                        card.nameText = fmName.elidedText( name, Qt::ElideRight, avail );
                        card.nameRect = QRect( left, 4, avail, 20 );
                        const int sw = qMax( 0, avail - pillW - gap );
                        card.sampleText = sample.isEmpty() ? QString()
                                                           : fmSample.elidedText( sample, Qt::ElideRight, sw );
                        card.sampleRect = QRect( left, 24, sw, 16 );
                }

                return card;
        }


        ContentPanel::ContentPanel( QWidget* parent )
                : QWidget( parent )
        {
                setFixedWidth( theme::Metrics::contentPanel );
                setProperty( "role", QStringLiteral( "contentPanel" ) );

                auto* root = new QVBoxLayout( this );
                root->setContentsMargins( 1, 0, 0, 0 ); // 1px left border painted in paintEvent
                root->setSpacing( 0 );

                // Top header: "Content" + selected type
                root->addWidget( makeSectionHeader( tr( "Content" ), &mTypeCaption, 40, false, this ) );

                // Object / Data tabs: what the selected object holds, or where the data comes from
                mTabBar = new QTabBar( this );
                mTabBar->setExpanding( true );
                mTabBar->setDrawBase( false );
                mTabBar->setFocusPolicy( Qt::TabFocus );
                mTabBar->addTab( tr( "Object" ) );
                mTabBar->addTab( tr( "Data" ) );
                mTabBar->setAccessibleName( tr( "Content panel section" ) );
                // Never wider than the panel: a long "Data · N to map" label scrolls inside
                // the bar instead of pushing the body off the fixed 300px width
                mTabBar->setMaximumWidth( theme::Metrics::contentPanel - 1 );
                root->addWidget( mTabBar );

                // Scrollable body
                mScroll = new QScrollArea( this );
                auto* scroll = mScroll;
                scroll->setWidgetResizable( true );
                scroll->setFrameShape( QFrame::NoFrame );
                scroll->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );

                // The body never grows wider than the viewport: a row that cannot shrink
                // clips inside itself instead of pushing every column card out of sight
                auto* inner = new FitWidthBody( scroll );
                auto* innerLayout = new QVBoxLayout( inner );
                innerLayout->setContentsMargins( 0, 0, 0, 0 );
                innerLayout->setSpacing( 0 );

                // Everything about the selected object lives in one container so the tabs can swap it
                mObjectTab = new FitWidthWidget( theme::Metrics::contentPanel - 13, inner );
                auto* objLayout = new QVBoxLayout( mObjectTab );
                objLayout->setContentsMargins( 0, 0, 0, 0 );
                objLayout->setSpacing( 0 );
                innerLayout->addWidget( mObjectTab );

                // Stacked editor section
                mEditorStack = new FitStackedWidget( inner );
                mEditorStack->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Maximum );

                // Page 0: Empty / Multiple selection
                auto* emptyPage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                auto* emptyL = new QVBoxLayout( emptyPage );
                emptyL->setContentsMargins( 16, 12, 16, 12 );
                auto* emptyCaption = new QLabel(
                        tr( "Select an object to edit its content, or open the Data tab to place columns from a Google Sheet or Redash query. Several objects at once: use the Arrange commands on the Home tab." ),
                        emptyPage );
                emptyCaption->setWordWrap( true );
                emptyCaption->setProperty( "role", QStringLiteral( "caption" ) );
                emptyL->addWidget( emptyCaption );
                mEditorStack->addWidget( emptyPage );

                // Page 1: Text (populated in installControls)
                mTextPage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                mEditorStack->addWidget( mTextPage );

                // Page 2: Barcode (populated in installControls)
                mBarcodePage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                mEditorStack->addWidget( mBarcodePage );

                // Page 3: Image (populated in installControls)
                mImagePage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                mEditorStack->addWidget( mImagePage );

                // Page 4: Shape (box / ellipse)
                auto* shapePage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                auto* shapeL = new QVBoxLayout( shapePage );
                shapeL->setContentsMargins( 16, 12, 16, 12 );
                auto* shapeCaption = new QLabel(
                        tr( "Boxes and ellipses have no content. Edit line, fill and shadow on the Shape tab." ),
                        shapePage );
                shapeCaption->setWordWrap( true );
                shapeCaption->setProperty( "role", QStringLiteral( "caption" ) );
                shapeL->addWidget( shapeCaption );
                mEditorStack->addWidget( shapePage );

                // Page 5: Line
                auto* linePage = new FitWidthWidget( theme::Metrics::contentPanel - 13, mEditorStack );
                auto* lineL = new QVBoxLayout( linePage );
                lineL->setContentsMargins( 16, 12, 16, 12 );
                auto* lineCaption = new QLabel(
                        tr( "Lines have no content. Edit width, color and size on the Line tab." ),
                        linePage );
                lineCaption->setWordWrap( true );
                lineCaption->setProperty( "role", QStringLiteral( "caption" ) );
                lineL->addWidget( lineCaption );
                mEditorStack->addWidget( linePage );

                objLayout->addWidget( mEditorStack );

                // A stacked widget is as tall as its tallest page; size it to the current page so
                // that short pages sit at the top and the Fields list follows directly (s03..s08).
                auto fitStackToPage = [this]( int current )
                {
                        for ( int i = 0; i < mEditorStack->count(); ++i )
                        {
                                mEditorStack->widget( i )->setSizePolicy( QSizePolicy::Preferred,
                                                                          i == current ? QSizePolicy::Preferred
                                                                                       : QSizePolicy::Ignored );
                        }
                        // Pages that are only a caption take just the room they need; the editors may grow
                        const bool captionOnly = ( current == PAGE_EMPTY || current == PAGE_SHAPE || current == PAGE_LINE );
                        if ( captionOnly && mEditorStack->widget( current ) && mEditorStack->widget( current )->layout() )
                        {
                                mEditorStack->setMaximumHeight(
                                        mEditorStack->widget( current )->layout()->totalHeightForWidth( theme::Metrics::contentPanel - 1 ) );
                        }
                        else
                        {
                                mEditorStack->setMaximumHeight( QWIDGETSIZE_MAX );
                        }
                        mEditorStack->updateGeometry();
                };
                connect( mEditorStack, &QStackedWidget::currentChanged, this, fitStackToPage );
                fitStackToPage( mEditorStack->currentIndex() );

                // Data section: the linked source, its columns, and the fields that still need one
                mDataSection = new FitWidthWidget( theme::Metrics::contentPanel - 13, inner );
                auto* dataLayout = new QVBoxLayout( mDataSection );
                dataLayout->setContentsMargins( 0, 0, 0, 0 );
                dataLayout->setSpacing( 0 );
                buildDataSection( mDataSection, dataLayout );
                innerLayout->addWidget( mDataSection );
                mDataSection->hide();

                mDataTimer = new QTimer( this );
                mDataTimer->setSingleShot( true );
                mDataTimer->setInterval( 80 );
                connect( mDataTimer, &QTimer::timeout, this, &ContentPanel::rebuildDataSection );

                // Fields section (hidden when merge has no keys)
                mFieldsSection = new FitWidthWidget( theme::Metrics::contentPanel - 13, inner );
                auto* fSecLayout = new QVBoxLayout( mFieldsSection );
                fSecLayout->setContentsMargins( 0, 0, 0, 0 );
                fSecLayout->setSpacing( 0 );
                fSecLayout->addWidget( makeSectionHeader( tr( "Fields" ), &mFieldsSourceLabel, 40, false, mFieldsSection ) );

                mFieldsListHost = new FitWidthWidget( theme::Metrics::contentPanel - 13, mFieldsSection );
                auto* fl = new QVBoxLayout( mFieldsListHost );
                fl->setContentsMargins( 0, 0, 0, 0 );
                fl->setSpacing( 0 );
                fSecLayout->addWidget( mFieldsListHost );
                mFieldsSection->hide();
                objLayout->addWidget( mFieldsSection );

                // Variables section: counters and fixed values, edited on Data > Variables
                mVariablesSection = new FitWidthWidget( theme::Metrics::contentPanel - 13, inner );
                auto* vSecLayout = new QVBoxLayout( mVariablesSection );
                vSecLayout->setContentsMargins( 0, 0, 0, 0 );
                vSecLayout->setSpacing( 0 );
                QLabel* manageLink = nullptr;
                vSecLayout->addWidget( makeSectionHeader( tr( "Variables" ), &manageLink, 32, true, mVariablesSection ) );
                manageLink->setTextFormat( Qt::RichText );
                manageLink->setText( tr( "<a href=\"#\">Manage...</a>" ) );
                manageLink->setCursor( Qt::PointingHandCursor );
                manageLink->setToolTip( tr( "Add or edit variables (Data > Variables)" ) );
                connect( manageLink, &QLabel::linkActivated, this, &ContentPanel::manageVariablesRequested );

                mVariablesListHost = new FitWidthWidget( theme::Metrics::contentPanel - 13, mVariablesSection );
                auto* vl = new QVBoxLayout( mVariablesListHost );
                vl->setContentsMargins( 0, 0, 0, 0 );
                vl->setSpacing( 0 );
                vSecLayout->addWidget( mVariablesListHost );
                objLayout->addWidget( mVariablesSection );

                innerLayout->addStretch( 1 );
                scroll->setWidget( inner );
                // Hard clamp: the body follows the viewport width whatever a child's minimum is
                scroll->viewport()->installEventFilter( this );
                root->addWidget( scroll, 1 );

                connect( mTabBar, &QTabBar::currentChanged, this, &ContentPanel::showTab );

                connect( &theme::Theme::instance(), &theme::Theme::changed,
                         this, &ContentPanel::onThemeChanged );
                onThemeChanged();
        }


        void ContentPanel::installControls( const TransplantedControls& controls )
        {
                // Page 1: Text
                {
                        auto* l = new QVBoxLayout( mTextPage );
                        l->setContentsMargins( 16, 12, 16, 12 );
                        l->setSpacing( 8 );

                        auto* lbl = new QLabel( tr( "Text" ), mTextPage );
                        lbl->setProperty( "role", QStringLiteral( "fieldLabel" ) );
                        l->addWidget( lbl );

                        if ( controls.textEdit )
                        {
                                controls.textEdit->setParent( mTextPage );
                                controls.textEdit->setMinimumHeight( 88 );
                                controls.textEdit->setMaximumHeight( 160 );
                                controls.textEdit->show();
                                l->addWidget( controls.textEdit );
                        }

                        auto* btnRow = new QHBoxLayout();
                        btnRow->setSpacing( 8 );
                        if ( controls.textInsertFieldButton )
                        {
                                controls.textInsertFieldButton->setParent( mTextPage );
                                controls.textInsertFieldButton->hide();
                                mTextFieldSource = qobject_cast<QPushButton*>( controls.textInsertFieldButton );
                        }
                        mTextFieldBtn = new RibbonDropButton(
                                tr( "Insert field" ), QStringLiteral( "braces" ),
                                RibbonButton::Size::Small, mTextPage );
                        if ( mTextFieldSource )
                        {
                                mTextFieldBtn->setMenu( mTextFieldSource->menu() );
                        }
                        btnRow->addWidget( mTextFieldBtn, 0, Qt::AlignVCenter );

                        auto* hint = new QLabel(
                                tr( "Plain text. Use\u00A0${field} for merge data." ), mTextPage );
                        hint->setWordWrap( true );
                        hint->setProperty( "role", QStringLiteral( "caption" ) );
                        btnRow->addWidget( hint, 1 );
                        l->addLayout( btnRow );
                }

                // Page 2: Barcode
                {
                        auto* l = new QVBoxLayout( mBarcodePage );
                        l->setContentsMargins( 16, 12, 16, 12 );
                        l->setSpacing( 8 );

                        auto* lbl = new QLabel( tr( "Barcode data" ), mBarcodePage );
                        lbl->setProperty( "role", QStringLiteral( "fieldLabel" ) );
                        l->addWidget( lbl );

                        if ( controls.barcodeDataEdit )
                        {
                                controls.barcodeDataEdit->setParent( mBarcodePage );
                                controls.barcodeDataEdit->setMinimumHeight( 88 );
                                controls.barcodeDataEdit->setMaximumHeight( 140 );
                                controls.barcodeDataEdit->show();
                                l->addWidget( controls.barcodeDataEdit );
                        }

                        if ( controls.barcodeInsertFieldButton )
                        {
                                controls.barcodeInsertFieldButton->setParent( mBarcodePage );
                                controls.barcodeInsertFieldButton->hide();
                                mBarcodeFieldSource = qobject_cast<QPushButton*>( controls.barcodeInsertFieldButton );
                        }
                        mBarcodeFieldBtn = new RibbonDropButton(
                                tr( "Insert field" ), QStringLiteral( "braces" ),
                                RibbonButton::Size::Small, mBarcodePage );
                        if ( mBarcodeFieldSource )
                        {
                                mBarcodeFieldBtn->setMenu( mBarcodeFieldSource->menu() );
                        }
                        l->addWidget( mBarcodeFieldBtn, 0, Qt::AlignLeft );
                }

                // Page 3: Image
                {
                        auto* l = new QVBoxLayout( mImagePage );
                        l->setContentsMargins( 16, 12, 16, 12 );
                        l->setSpacing( 8 );

                        auto* lbl = new QLabel( tr( "Image file" ), mImagePage );
                        lbl->setProperty( "role", QStringLiteral( "fieldLabel" ) );
                        l->addWidget( lbl );

                        mImageFileMirror = new QLineEdit( mImagePage );
                        mImageFileMirror->setReadOnly( true );
                        mImageFileMirror->setPlaceholderText( tr( "None" ) );
                        mImageFileMirror->setFixedHeight( theme::Metrics::field );
                        if ( controls.imageFilenameSource )
                        {
                                mImageFileMirror->setText( controls.imageFilenameSource->text() );
                                connect( controls.imageFilenameSource, &QLineEdit::textChanged,
                                         mImageFileMirror, &QLineEdit::setText );
                        }
                        l->addWidget( mImageFileMirror );

                        auto* row = new WrappingRow( mImagePage );

                        auto* browseBtn = new QPushButton( tr( "Browse..." ), mImagePage );
                        if ( controls.imageBrowseSource )
                        {
                                connect( browseBtn, &QPushButton::clicked,
                                         controls.imageBrowseSource, &QPushButton::click );
                        }

                        if ( controls.imageFieldButton )
                        {
                                controls.imageFieldButton->setParent( mImagePage );
                                controls.imageFieldButton->hide();
                                mImageFieldSource = qobject_cast<QPushButton*>( controls.imageFieldButton );
                        }
                        mImageFieldBtn = new RibbonDropButton(
                                tr( "Use merge field" ), QStringLiteral( "braces" ),
                                RibbonButton::Size::Small, mImagePage );
                        if ( mImageFieldSource )
                        {
                                mImageFieldBtn->setMenu( mImageFieldSource->menu() );
                        }
                        // The row wraps when the two buttons cannot share the panel width
                        row->setWidgets( { browseBtn, mImageFieldBtn } );
                        l->addWidget( row );
                }

                syncFieldButtons();
        }


        void ContentPanel::setModel( model::Model* model )
        {
                if ( mModel )
                {
                        disconnect( mModel, nullptr, this, nullptr );
                }
                mModel = model;
                if ( mModel )
                {
                        connect( mModel, &model::Model::mergeChanged,
                                 this, &ContentPanel::refreshFieldsAndVariables );
                        connect( mModel, &model::Model::mergeSourceChanged,
                                 this, &ContentPanel::refreshFieldsAndVariables );
                        connect( mModel, &model::Model::variablesChanged,
                                 this, &ContentPanel::refreshFieldsAndVariables );

                        connect( mModel, &model::Model::changed,
                                 this, &ContentPanel::scheduleDataRefresh );
                        connect( mModel, &model::Model::sourceDataChanged,
                                 this, &ContentPanel::scheduleDataRefresh );
                        connect( mModel, &model::Model::sourceDataChanged,
                                 this, &ContentPanel::syncFieldButtons );
                        connect( mModel, &model::Model::externalDataSourceChanged,
                                 this, &ContentPanel::scheduleDataRefresh );
                        connect( mModel, &model::Model::fillRowsChanged,
                                 this, &ContentPanel::scheduleDataRefresh );
                }
                refreshFieldsAndVariables();
                mHadSource = false;
                mAutoRowPreviewDone = false;
                mPreviewRow = 0;
                if ( mShowRowCheck && mShowRowCheck->isChecked() )
                {
                        mShowRowCheck->setChecked( false );   // also turns it off in the editor
                }
                mDataSignature.clear();
                rebuildDataSection();
        }


        QString ContentPanel::columnMimeType()
        {
                return QStringLiteral( "application/x-glabels-column" );
        }


        QString ContentPanel::blankColumnToken()
        {
                return QStringLiteral( "__glabels_blank__" );
        }


        QString ContentPanel::resetColumnToken()
        {
                return QStringLiteral( "__glabels_auto__" );
        }


        void ContentPanel::setSourceStatus( const QString& title, const QString& status, bool isError, bool isBusy )
        {
                mSourceTitle  = title;
                mSourceStatus = status;
                mSourceError  = isError;
                mSourceBusy   = isBusy;
                scheduleDataRefresh();
        }


        void ContentPanel::revealDataSection()
        {
                if ( mTabBar )
                {
                        mTabBar->setCurrentIndex( TAB_DATA );
                }
        }


        ///
        /// Swap between the object editor (with its Fields and Variables) and the Data section.
        ///
        void ContentPanel::showTab( int index )
        {
                if ( !mObjectTab || !mDataSection )
                {
                        return;
                }
                const bool data = ( index == TAB_DATA );
                mObjectTab->setVisible( !data );
                mDataSection->setVisible( data );
                if ( mScroll )
                {
                        mScroll->verticalScrollBar()->setValue( 0 );
                }
        }


        ///
        /// The Data tab carries a warning colour and a count while label fields still have no column.
        ///
        void ContentPanel::updateTabBadge( int nNeedingColumn )
        {
                if ( !mTabBar )
                {
                        return;
                }
                const bool needs = nNeedingColumn > 0;
                mTabBar->setTabText( TAB_DATA, needs ? tr( "Data · %1 to map" ).arg( nNeedingColumn ) : tr( "Data" ) );
                mTabBar->setTabTextColor( TAB_DATA, needs ? theme::Theme::instance().palette().warn : QColor() );
                mTabBar->setTabToolTip( TAB_DATA, needs ? needsColumnText( nNeedingColumn )
                                                        : tr( "Columns of the linked data source" ) );
        }


        void ContentPanel::scheduleDataRefresh()
        {
                if ( mDataTimer )
                {
                        mDataTimer->start();
                }
        }


        ///
        /// The static parts of the Data section.  The column and field rows are rebuilt by
        /// rebuildDataSection() whenever the source, the label or the column choices change.
        ///
        void ContentPanel::buildDataSection( QWidget* parent, QVBoxLayout* into )
        {
                into->addWidget( makeSectionHeader( tr( "Source" ), &mDataCaption, 40, false, parent ) );

                auto* body = new FitWidthWidget( theme::Metrics::contentPanel - 45, parent );
                auto* bl = new QVBoxLayout( body );
                bl->setContentsMargins( 16, 10, 16, 10 );
                bl->setSpacing( 8 );

                // No source yet
                mDataEmptyBox = new FitWidthWidget( theme::Metrics::contentPanel - 45, body );
                auto* el = new QVBoxLayout( mDataEmptyBox );
                el->setContentsMargins( 0, 0, 0, 0 );
                el->setSpacing( 8 );
                auto* emptyCaption = new QLabel(
                        tr( "Fill labels from a Google Sheet or a Redash query. Its columns appear here: drag one onto the label to place it. Have a file instead? Bring its rows in from CSV or Excel." ),
                        mDataEmptyBox );
                emptyCaption->setWordWrap( true );
                emptyCaption->setProperty( "role", QStringLiteral( "caption" ) );
                el->addWidget( emptyCaption );
                auto* connectRow = new WrappingRow( mDataEmptyBox );
                auto* sheetsBtn = new QPushButton( tr( "Google Sheets..." ), mDataEmptyBox );
                auto* redashBtn = new QPushButton( tr( "Redash..." ), mDataEmptyBox );
                connectRow->setWidgets( { sheetsBtn, redashBtn } );
                el->addWidget( connectRow );
                auto* fileRow = new WrappingRow( mDataEmptyBox );
                auto* csvBtn = new QPushButton( tr( "CSV file..." ), mDataEmptyBox );
                auto* xlsxBtn = new QPushButton( tr( "Excel file..." ), mDataEmptyBox );
                fileRow->setWidgets( { csvBtn, xlsxBtn } );
                el->addWidget( fileRow );
                connect( csvBtn, &QPushButton::clicked, this, [this]() { emit importFileRequested( false ); } );
                connect( xlsxBtn, &QPushButton::clicked, this, [this]() { emit importFileRequested( true ); } );
                connect( sheetsBtn, &QPushButton::clicked, this,
                         [this]() { emit connectSourceRequested( model::ExternalSourceKind::GoogleSheets ); } );
                connect( redashBtn, &QPushButton::clicked, this,
                         [this]() { emit connectSourceRequested( model::ExternalSourceKind::Redash ); } );
                bl->addWidget( mDataEmptyBox );

                // A source is linked
                mDataSourceBox = new FitWidthWidget( theme::Metrics::contentPanel - 45, body );
                auto* sl = new QVBoxLayout( mDataSourceBox );
                sl->setContentsMargins( 0, 0, 0, 0 );
                sl->setSpacing( 4 );
                mDataTitleLabel = new QLabel( mDataSourceBox );
                mDataTitleLabel->setProperty( "role", QStringLiteral( "fieldLabel" ) );
                mDataTitleLabel->setWordWrap( true );
                mDataStatusLabel = new QLabel( mDataSourceBox );
                mDataStatusLabel->setProperty( "role", QStringLiteral( "caption" ) );
                mDataStatusLabel->setWordWrap( true );
                sl->addWidget( mDataTitleLabel );
                sl->addWidget( mDataStatusLabel );
                auto* btnRow = new WrappingRow( mDataSourceBox );
                mDataRefreshBtn = new QPushButton( tr( "Refresh" ), mDataSourceBox );
                mDataChangeBtn  = new QPushButton( tr( "Settings..." ), mDataSourceBox );
                mDataChangeBtn->setToolTip( tr( "Change the sheet, query or sign-in" ) );
                mDataDisconnectBtn = new QPushButton( tr( "Disconnect" ), mDataSourceBox );
                mDataDisconnectBtn->setToolTip( tr( "Unlink this data source from the label (the label keeps its fields)" ) );
                for ( QPushButton* b : { mDataRefreshBtn, mDataChangeBtn, mDataDisconnectBtn } )
                {
                        // A touch narrower than the default padding so all three share one line
                        // at the real panel width; WrappingRow reflows them if they cannot
                        b->setStyleSheet( QStringLiteral( "QPushButton { padding-left: 10px; padding-right: 10px; }" ) );
                }
                btnRow->setWidgets( { mDataRefreshBtn, mDataChangeBtn, mDataDisconnectBtn } );
                sl->addWidget( btnRow );
                connect( mDataRefreshBtn, &QPushButton::clicked, this, &ContentPanel::refreshSourceRequested );
                connect( mDataDisconnectBtn, &QPushButton::clicked, this, &ContentPanel::disconnectSourceRequested );
                connect( mDataChangeBtn, &QPushButton::clicked, this, [this]()
                {
                        const auto kind = mModel ? mModel->externalDataSource().kind
                                                 : model::ExternalSourceKind::GoogleSheets;
                        emit connectSourceRequested( kind );
                } );
                bl->addWidget( mDataSourceBox );

                // Show a row's data on the label.  Two narrow rows rather than one wide one,
                // so neither the switch nor the row picker clips at the fixed 300px width.
                mRowNavBox = new FitWidthWidget( theme::Metrics::contentPanel - 45, body );
                auto* rlWrap = new QVBoxLayout( mRowNavBox );
                rlWrap->setContentsMargins( 0, 0, 0, 0 );
                rlWrap->setSpacing( 2 );

                auto* rl = new QHBoxLayout();
                rl->setContentsMargins( 0, 0, 0, 0 );
                rl->setSpacing( 6 );
                mShowRowCheck = new QCheckBox( tr( "Show row data" ), mRowNavBox );
                mShowRowCheck->setToolTip( tr( "Show the values of one row on the label instead of ${field} placeholders" ) );
                mShowRowCheck->setMaximumWidth( 255 );   // a checkbox cannot elide: bound it at huge fonts
                rl->addWidget( mShowRowCheck );
                rl->addStretch( 1 );
                rlWrap->addLayout( rl );

                mRowPrevBtn = new QToolButton( mRowNavBox );
                mRowPrevBtn->setText( QStringLiteral( "‹" ) );
                mRowPrevBtn->setAccessibleName( tr( "Previous row" ) );
                // Glyph buttons: fixed at any font scale (the panel is 300px; the row
                // indicator needs the room), so mark them as intentional fixed-width
                mRowPrevBtn->setFixedWidth( 20 );
                mRowPrevBtn->setProperty( "elides", true );
                mRowNextBtn = new QToolButton( mRowNavBox );
                mRowNextBtn->setText( QStringLiteral( "›" ) );
                mRowNextBtn->setAccessibleName( tr( "Next row" ) );
                mRowNextBtn->setFixedWidth( 20 );
                mRowNextBtn->setProperty( "elides", true );
                mRowLabel = new QLabel( mRowNavBox );
                mRowLabel->setProperty( "role", QStringLiteral( "caption" ) );
                mRowLabel->setMaximumWidth( 200 );
                mRowLabel->setProperty( "elides", true );

                auto* nav = new QHBoxLayout();
                nav->setContentsMargins( 0, 0, 0, 0 );
                nav->setSpacing( 6 );
                nav->addStretch( 1 );
                nav->addWidget( mRowPrevBtn );
                nav->addWidget( mRowLabel );
                nav->addWidget( mRowNextBtn );
                rlWrap->addLayout( nav );

                bl->addWidget( mRowNavBox );
                connect( mShowRowCheck, &QCheckBox::toggled, this, [this]( bool on )
                {
                        updateRowNav();
                        emit showRowDataToggled( on );
                        emit previewRowChanged( mPreviewRow );
                } );
                connect( mRowPrevBtn, &QToolButton::clicked, this, [this]() { stepPreviewRow( -1 ); } );
                connect( mRowNextBtn, &QToolButton::clicked, this, [this]() { stepPreviewRow( +1 ); } );
                mRowPrevBtn->setToolTip( tr( "Previous row (Ctrl+Alt+Left)" ) );
                mRowNextBtn->setToolTip( tr( "Next row (Ctrl+Alt+Right)" ) );
                auto* prevKey = new QShortcut( QKeySequence( Qt::CTRL | Qt::ALT | Qt::Key_Left ), this );
                auto* nextKey = new QShortcut( QKeySequence( Qt::CTRL | Qt::ALT | Qt::Key_Right ), this );
                connect( prevKey, &QShortcut::activated, this, [this]() { if ( mShowRowCheck->isChecked() ) { stepPreviewRow( -1 ); } } );
                connect( nextKey, &QShortcut::activated, this, [this]() { if ( mShowRowCheck->isChecked() ) { stepPreviewRow( +1 ); } } );

                // The last step of the workflow, always one click away
                mRowsPrintBtn = new QPushButton( tr( "Rows and print →" ), body );
                mRowsPrintBtn->setProperty( "elides", true );
                mRowsPrintBtn->setMaximumWidth( 255 );   // bounded for bigger fonts
                mRowsPrintBtn->setToolTip( tr( "Choose rows, set quantities and print (Data > Fill)" ) );
                bl->addWidget( mRowsPrintBtn );
                connect( mRowsPrintBtn, &QPushButton::clicked, this, &ContentPanel::rowsAndPrintRequested );

                into->addWidget( body );

                // Fields that still need a column come first: they block a correct print
                mNeedsHeader = new QLabel( parent );
                mNeedsHeader->setProperty( "role", QStringLiteral( "caption" ) );
                mNeedsHeader->setContentsMargins( 16, 4, 16, 4 );
                mNeedsHeader->setMaximumWidth( 260 );
                mNeedsHeader->setProperty( "elides", true );
                into->addWidget( mNeedsHeader );

                mNeedsHost = new FitWidthWidget( theme::Metrics::contentPanel - 45, parent );
                auto* nl = new QVBoxLayout( mNeedsHost );
                nl->setContentsMargins( 16, 0, 16, 8 );
                nl->setSpacing( 6 );
                into->addWidget( mNeedsHost );

                // Columns
                mColumnsHeader = new QLabel( tr( "Columns" ), parent );
                mColumnsHeader->setProperty( "role", QStringLiteral( "caption" ) );
                mColumnsHeader->setContentsMargins( 16, 6, 16, 4 );
                mColumnsHeader->setMaximumWidth( 260 );
                mColumnsHeader->setProperty( "elides", true );
                into->addWidget( mColumnsHeader );

                mColumnsHost = new FitWidthWidget( theme::Metrics::contentPanel - 45, parent );
                auto* cl = new QVBoxLayout( mColumnsHost );
                cl->setContentsMargins( 0, 0, 0, 0 );
                cl->setSpacing( 0 );
                into->addWidget( mColumnsHost );

                // Fields the person has already pointed at a column (or left blank): change or reset
                mMappedToggle = new QToolButton( parent );
                mMappedToggle->setToolButtonStyle( Qt::ToolButtonTextOnly );
                mMappedToggle->setAutoRaise( true );
                mMappedToggle->setCursor( Qt::PointingHandCursor );
                mMappedToggle->setProperty( "role", QStringLiteral( "caption" ) );
                mMappedToggle->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
                mMappedToggle->setMaximumWidth( theme::Metrics::contentPanel - 13 );
                mMappedToggle->setProperty( "elides", true );   // the trailing "(N)" may elide
                into->addWidget( mMappedToggle );
                connect( mMappedToggle, &QToolButton::clicked, this, [this]()
                {
                        mMappedOpen = !mMappedOpen;
                        mDataSignature.clear();
                        rebuildDataSection();
                } );

                mMappedHost = new FitWidthWidget( theme::Metrics::contentPanel - 45, parent );
                auto* ml = new QVBoxLayout( mMappedHost );
                ml->setContentsMargins( 16, 0, 16, 8 );
                ml->setSpacing( 6 );
                into->addWidget( mMappedHost );
        }


        void ContentPanel::stepPreviewRow( int delta )
        {
                const int n = mModel ? static_cast<int>( mModel->fillRows().size() ) : 0;
                if ( n <= 0 )
                {
                        return;
                }
                mPreviewRow = qBound( 0, mPreviewRow + delta, n - 1 );
                updateRowNav();
                scheduleDataRefresh();   // the column samples follow the row
                emit previewRowChanged( mPreviewRow );
        }


        void ContentPanel::updateRowNav()
        {
                const int n = mModel ? static_cast<int>( mModel->fillRows().size() ) : 0;
                if ( n > 0 )
                {
                        mPreviewRow = qBound( 0, mPreviewRow, n - 1 );
                }
                const bool on = mShowRowCheck && mShowRowCheck->isChecked();
                mShowRowCheck->setEnabled( n > 0 );
                mRowPrevBtn->setEnabled( on && n > 0 && mPreviewRow > 0 );
                mRowNextBtn->setEnabled( on && n > 0 && mPreviewRow < n - 1 );
                QString rowText = n > 0 ? tr( "Row %1 of %2" ).arg( mPreviewRow + 1 ).arg( n ) : tr( "No rows" );
                if ( n > 0 && mModel && !mModel->sourceColumns().isEmpty() )
                {
                        const QString who = mModel->sourceRows().value( mPreviewRow ).value( mModel->sourceColumns().first() ).trimmed();
                        if ( !who.isEmpty() )
                        {
                                rowText += QStringLiteral( " · " ) + QFontMetrics( mRowLabel->font() ).elidedText( who, Qt::ElideRight, 90 );
                        }
                }
                // Elided to a budget the row picker can always afford at the panel width
                // ("Row 1 of 2 · A-1" and the like stay complete in normal fonts)
                mRowLabel->setText( QFontMetrics( mRowLabel->font() ).elidedText( rowText, Qt::ElideRight, 200 ) );
                mRowLabel->setEnabled( on && n > 0 );
        }


        ///
        /// Rebuild the source summary, the column list and the "Needs a column" rows.
        /// Skipped when nothing they show has changed, so an open drop-down is never pulled away.
        ///
        void ContentPanel::rebuildDataSection()
        {
                if ( !mDataSection )
                {
                        return;
                }

                const bool hasSource = mModel && mModel->externalDataSource().isValid();
                const bool isFile    = hasSource && mModel->externalDataSource().kind == model::ExternalSourceKind::File;
                const QStringList columns = mModel ? mModel->sourceColumns() : QStringList();
                const QList<model::FieldBinding> bindings = mModel ? model::FieldBindings::compute( *mModel, columns )
                                                                   : QList<model::FieldBinding>();
                const int nRows = mModel ? static_cast<int>( mModel->fillRows().size() ) : 0;

                // What the section shows, as one string
                QString sig;
                sig += !hasSource ? QStringLiteral( "-|" ) : ( isFile ? QStringLiteral( "F|" ) : QStringLiteral( "S|" ) );
                sig += mSourceTitle + QLatin1Char( '|' ) + mSourceStatus + QLatin1Char( '|' )
                       + ( mSourceError ? QLatin1Char( 'E' ) : QLatin1Char( 'o' ) )
                       + ( mSourceBusy ? QLatin1Char( 'B' ) : QLatin1Char( 'o' ) ) + QLatin1Char( '|' );
                sig += columns.join( QLatin1Char( '\x1f' ) ) + QLatin1Char( '|' );
                if ( !columns.isEmpty() && mModel && !mModel->sourceRows().isEmpty() )
                {
                        const auto& rows = mModel->sourceRows();
                        const auto& first = rows.at( qBound( 0, mPreviewRow, static_cast<int>( rows.size() ) - 1 ) );
                        for ( const QString& c : columns )
                        {
                                sig += first.value( c ) + QLatin1Char( '\x1f' );
                        }
                }
                for ( const auto& b : bindings )
                {
                        sig += b.field + QLatin1Char( ':' ) + QString::number( static_cast<int>( b.match.kind ) )
                               + b.match.column + QLatin1Char( b.isComputed ? 'c' : 'v' )
                               + QLatin1Char( b.isConstant ? 'k' : 'v' ) + QLatin1Char( ';' );
                }
                sig += QString::number( nRows );
                if ( sig == mDataSignature )
                {
                        return;
                }
                mDataSignature = sig;

                // Source summary
                mDataEmptyBox->setVisible( !hasSource );
                mDataSourceBox->setVisible( hasSource );
                QString title = mSourceTitle;
                if ( title.isEmpty() && hasSource )
                {
                        title = mModel->externalDataSource().summaryText();
                }
                mDataTitleLabel->setText( title );
                mDataStatusLabel->setText( mSourceStatus );
                mDataStatusLabel->setStyleSheet( mSourceError
                                                 ? QStringLiteral( "color: %1;" ).arg( theme::Theme::instance().palette().warn.name() )
                                                 : QString() );
                mDataStatusLabel->setVisible( !mSourceStatus.isEmpty() );
                mDataRefreshBtn->setEnabled( !mSourceBusy );
                mDataRefreshBtn->setVisible( hasSource );
                mDataChangeBtn->setVisible( hasSource );
                mDataChangeBtn->setToolTip( isFile
                                            ? tr( "Choose a different data file (keeps column choices)" )
                                            : tr( "Change the sheet, query or sign-in" ) );
                mDataDisconnectBtn->setVisible( hasSource );
                if ( isFile )
                {
                        mDataDisconnectBtn->setText( tr( "Unlink file" ) );
                        mDataDisconnectBtn->setToolTip( tr( "Unlink this file and clear its rows (the label keeps its fields)" ) );
                }
                else
                {
                        mDataDisconnectBtn->setText( tr( "Disconnect" ) );
                        mDataDisconnectBtn->setToolTip( tr( "Unlink this data source from the label (the label keeps its fields)" ) );
                }
                mDataCaption->setText( nRows > 0 ? rowsText( nRows ) : QString() );

                mRowNavBox->setVisible( nRows > 0 );
                updateRowNav();

                // Show the label with real data the first time rows arrive for a label that already uses a column
                if ( nRows == 0 )
                {
                        mAutoRowPreviewDone = false;
                }
                else if ( !mAutoRowPreviewDone )
                {
                        bool anyApplied = false;
                        for ( const auto& b : bindings )
                        {
                                anyApplied = anyApplied || b.match.isApplied();
                        }
                        if ( anyApplied )
                        {
                                mAutoRowPreviewDone = true;
                                mShowRowCheck->setChecked( true );
                        }
                }

                // Clear the dynamic rows
                auto clearHost = []( QWidget* host )
                {
                        auto* l = qobject_cast<QVBoxLayout*>( host->layout() );
                        while ( l && l->count() > 0 )
                        {
                                QLayoutItem* item = l->takeAt( 0 );
                                if ( QWidget* w = item->widget() )
                                {
                                        w->hide();
                                        w->deleteLater();
                                }
                                delete item;
                        }
                };
                clearHost( mColumnsHost );
                clearHost( mNeedsHost );
                clearHost( mMappedHost );

                // Columns: which label fields each one fills
                QMap<QString,QStringList> fieldsByColumn;
                QStringList labelFields;
                for ( const auto& b : bindings )
                {
                        labelFields.append( b.field );
                        if ( b.match.isApplied() )
                        {
                                fieldsByColumn[ b.match.column ].append( b.field );
                        }
                }

                // Samples come from the row being previewed (the first one until the person steps)
                const QMap<QString,QString> firstRow = ( mModel && !mModel->sourceRows().isEmpty() )
                        ? mModel->sourceRows().at( qBound( 0, mPreviewRow, static_cast<int>( mModel->sourceRows().size() ) - 1 ) )
                        : QMap<QString,QString>();

                auto* cl = qobject_cast<QVBoxLayout*>( mColumnsHost->layout() );
                int nShown = 0;
                for ( const QString& col : columns )
                {
                        if ( col.trimmed().isEmpty() )
                        {
                                continue;
                        }
                        ++nShown;

                        QString useText;
                        bool    used = false;
                        bool    draggable = true;
                        if ( model::ColumnMatcher::isControlColumn( col, labelFields ) )
                        {
                                useText   = model::ColumnMatcher::isQuantityColumn( col, labelFields )
                                                    ? tr( "Quantity" ) : tr( "Print flag" );
                                draggable = false;
                        }
                        else if ( col.contains( QLatin1Char( '}' ) ) || col.contains( QLatin1Char( ':' ) ) )
                        {
                                // ${...} cannot refer to a name with these characters
                                useText   = tr( "Rename to use" );
                                draggable = false;
                        }
                        else if ( fieldsByColumn.contains( col ) )
                        {
                                const QStringList& fs = fieldsByColumn[ col ];
                                used    = true;
                                useText = ( fs.size() == 1 && fs.first() == col ) ? tr( "On label" )
                                                                                  : tr( "Fills ${%1}" ).arg( fs.join( QStringLiteral( "}, ${" ) ) );
                        }
                        else
                        {
                                useText = tr( "Not on label" );
                        }

                        auto* chipRow = new ColumnChipRow( col, firstRow.value( col ), useText, used, draggable,
                                                           [this]( const QString& k ) { emit fieldActivated( k ); },
                                                           mColumnsHost );
                        chipRow->setAddNewHandler( [this]( const QString& k ) { emit columnAddRequested( k ); } );
                        cl->addWidget( chipRow );
                }
                mColumnsHeader->setVisible( nShown > 0 );
                mColumnsHeader->setText( QFontMetrics( mColumnsHeader->font() )
                                                 .elidedText( tr( "Columns · drag onto the label" ),
                                                              Qt::ElideRight, 250 ) );
                mColumnsHost->setVisible( nShown > 0 );

                // Fields that still need a column
                const QList<model::FieldBinding> needs = model::FieldBindings::needingColumn( bindings );
                const bool showNeeds = hasSource && !columns.isEmpty() && !needs.isEmpty();
                updateTabBadge( showNeeds ? static_cast<int>( needs.size() ) : 0 );
                if ( hasSource != mHadSource )
                {
                        // Connecting a source opens its columns; unlinking returns to the object editor
                        mTabBar->setCurrentIndex( hasSource ? TAB_DATA : TAB_OBJECT );
                        mHadSource = hasSource;
                }
                mNeedsHeader->setVisible( showNeeds );
                mNeedsHost->setVisible( showNeeds );
                if ( showNeeds )
                {
                        mNeedsHeader->setText( QFontMetrics( mNeedsHeader->font() )
                                                       .elidedText( tr( "Needs a column (%1)" ).arg( needs.size() ),
                                                                    Qt::ElideRight, 250 ) );
                        auto* nl = qobject_cast<QVBoxLayout*>( mNeedsHost->layout() );
                        for ( const auto& b : needs )
                        {
                                auto* row = new FitWidthWidget( theme::Metrics::contentPanel - 77, mNeedsHost );
                                auto* rowL = new QVBoxLayout( row );
                                rowL->setContentsMargins( 0, 0, 0, 0 );
                                rowL->setSpacing( 4 );

                                auto* line = new QHBoxLayout();
                                line->setSpacing( 8 );
                                auto* chip = new QLabel( row );
                                chip->setFont( theme::Theme::instance().monoFont( 12 ) );
                                chip->setStyleSheet( QStringLiteral( "QLabel { color: %1; background: %2; border-radius: 6px; padding: 3px 8px; }" )
                                                     .arg( theme::Theme::instance().palette().accent.name(),
                                                           theme::Theme::instance().palette().tint.name() ) );
                                chip->setMaximumWidth( 104 );
                                chip->setProperty( "elides", true );
                                // A long field name elides inside the chip; the tooltip keeps it all
                                chip->setText( QFontMetrics( chip->font() ).elidedText(
                                                       QStringLiteral( "${%1}" ).arg( b.field ), Qt::ElideRight, 80 ) );
                                chip->setToolTip( QStringLiteral( "${%1}" ).arg( b.field ) );
                                line->addWidget( chip );

                                auto* combo = new QComboBox( row );
                                combo->setAccessibleName( tr( "Column for %1" ).arg( b.field ) );
                                combo->addItem( tr( "Choose column..." ), QString() );
                                for ( const QString& col : columns )
                                {
                                        if ( !col.trimmed().isEmpty() )
                                        {
                                                combo->addItem( col, col );
                                        }
                                }
                                combo->insertSeparator( combo->count() );
                                combo->addItem( tr( "Leave blank" ), blankColumnToken() );
                                combo->setSizeAdjustPolicy( QComboBox::AdjustToMinimumContentsLengthWithIcon );
                                combo->setMinimumContentsLength( 4 );
                                line->addWidget( combo, 1 );
                                rowL->addLayout( line );

                                const QString field = b.field;
                                connect( combo, QOverload<int>::of( &QComboBox::activated ), this, [this, combo, field]( int )
                                {
                                        const QString col = combo->currentData().toString();
                                        if ( !col.isEmpty() )
                                        {
                                                emit columnChosen( field, col );
                                        }
                                } );

                                if ( b.match.kind == model::ColumnMatch::Kind::Suggested )
                                {
                                        // The suggested column name can be far wider than the panel:
                                        // elide the label, keep the full text in the tooltip
                                        const QString suggestedShort = QFontMetrics( row->font() ).elidedText( b.match.column, Qt::ElideRight, 150 );
                                        auto* use = new QPushButton( tr( "Use “%1”" ).arg( suggestedShort ), row );
                                        use->setFlat( true );
                                        use->setCursor( Qt::PointingHandCursor );
                                        use->setToolTip( tr( "This column looks like a match for %1: %2" )
                                                             .arg( b.field, b.match.column ) );
                                        use->setProperty( "elides", true );
                                        use->setMaximumWidth( 240 );
                                        use->setStyleSheet( QStringLiteral( "QPushButton { color: %1; text-align: left; border: none; padding: 0 2px; }" )
                                                            .arg( theme::Theme::instance().palette().accent.name() ) );
                                        const QString suggested = b.match.column;
                                        connect( use, &QPushButton::clicked, this, [this, field, suggested]()
                                        {
                                                emit columnChosen( field, suggested );
                                        } );
                                        rowL->addWidget( use, 0, Qt::AlignLeft );
                                }
                                nl->addWidget( row );
                        }
                }

                // Fields already pointed at a column (or left blank): change them or go back to automatic
                // The toggle keeps the words "Fields you mapped" readable: only the trailing
                // "(N)" ever yields to the ellipsis when the panel is tight
                QList<model::FieldBinding> mapped;
                for ( const auto& b : bindings )
                {
                        if ( b.match.kind == model::ColumnMatch::Kind::Mapped || b.match.kind == model::ColumnMatch::Kind::Blank )
                        {
                                mapped.append( b );
                        }
                }
                const bool showMapped = hasSource && !columns.isEmpty() && !mapped.isEmpty();
                mMappedToggle->setVisible( showMapped );
                mMappedHost->setVisible( showMapped && mMappedOpen );
                if ( showMapped )
                {
                        const QFontMetrics toggleFm( mMappedToggle->font() );
                        const QString toggleCore = ( mMappedOpen ? QStringLiteral( "▾ " ) : QStringLiteral( "▸ " ) )
                                                   + tr( "Fields you mapped" );
                        const QString toggleTail = QStringLiteral( " (%1)" ).arg( mapped.size() );
                        const int coreW = toggleFm.horizontalAdvance( toggleCore );
                        const int fullW = coreW + toggleFm.horizontalAdvance( toggleTail );
                        mMappedToggle->setText( fullW <= 250
                                                ? toggleCore + toggleTail
                                                : toggleCore + toggleFm.elidedText( toggleTail, Qt::ElideRight,
                                                                                     qMax( 0, 250 - coreW ) ) );
                        mMappedToggle->setAccessibleName( tr( "Fields you mapped, %1" ).arg( mapped.size() ) );
                        auto* ml = qobject_cast<QVBoxLayout*>( mMappedHost->layout() );
                        for ( const auto& b : mapped )
                        {
                                auto* line = new QHBoxLayout();
                                line->setSpacing( 8 );
                                auto* row = new FitWidthWidget( theme::Metrics::contentPanel - 77, mMappedHost );
                                row->setLayout( line );
                                line->setContentsMargins( 0, 0, 0, 0 );

                                auto* chip = new QLabel( row );
                                chip->setFont( theme::Theme::instance().monoFont( 12 ) );
                                chip->setMaximumWidth( 96 );
                                chip->setProperty( "elides", true );
                                chip->setText( QFontMetrics( chip->font() ).elidedText(
                                                       QStringLiteral( "${%1}" ).arg( b.field ), Qt::ElideRight, 80 ) );
                                chip->setToolTip( QStringLiteral( "${%1}" ).arg( b.field ) );
                                line->addWidget( chip );

                                auto* combo = new QComboBox( row );
                                combo->setAccessibleName( tr( "Column for %1" ).arg( b.field ) );
                                for ( const QString& col : columns )
                                {
                                        if ( !col.trimmed().isEmpty() )
                                        {
                                                combo->addItem( col, col );
                                        }
                                }
                                combo->insertSeparator( combo->count() );
                                combo->addItem( tr( "Leave blank" ), blankColumnToken() );
                                combo->addItem( tr( "Match by name again" ), resetColumnToken() );
                                const int cur = combo->findData( b.match.kind == model::ColumnMatch::Kind::Blank ? blankColumnToken()
                                                                                                                 : b.match.column );
                                combo->setCurrentIndex( cur >= 0 ? cur : 0 );
                                combo->setSizeAdjustPolicy( QComboBox::AdjustToMinimumContentsLengthWithIcon );
                                combo->setMinimumContentsLength( 4 );
                                line->addWidget( combo, 1 );

                                const QString field = b.field;
                                connect( combo, QOverload<int>::of( &QComboBox::activated ), this, [this, combo, field]( int )
                                {
                                        const QString col = combo->currentData().toString();
                                        if ( !col.isEmpty() )
                                        {
                                                emit columnChosen( field, col );
                                        }
                                } );
                                ml->addWidget( row );
                        }
                }

                // The way forward: choose rows, set quantities, print
                mRowsPrintBtn->setVisible( hasSource || nRows > 0 );
                const QString rowsPrintLabel = nRows > 0 ? tr( "Rows and print (%1) →" ).arg( rowsText( nRows ) )
                                                        : tr( "Rows and print →" );
                mRowsPrintBtn->setText( QFontMetrics( mRowsPrintBtn->font() )
                                                 .elidedText( rowsPrintLabel, Qt::ElideRight, 215 ) );

                fitScrollBody();
        }


        void ContentPanel::setSelectionKind( SelectionKind kind )
        {
                const SelectionKind previous = mSelectionKind;
                mSelectionKind = kind;
                switch ( kind )
                {
                case SelectionKind::Text:
                        mTypeCaption->setText( tr( "Text" ) );
                        mEditorStack->setCurrentIndex( PAGE_TEXT );
                        break;
                case SelectionKind::Barcode:
                        mTypeCaption->setText( tr( "Barcode" ) );
                        mEditorStack->setCurrentIndex( PAGE_BARCODE );
                        break;
                case SelectionKind::Image:
                        mTypeCaption->setText( tr( "Image" ) );
                        mEditorStack->setCurrentIndex( PAGE_IMAGE );
                        break;
                case SelectionKind::Box:
                case SelectionKind::Ellipse:
                        mTypeCaption->setText( tr( "Shape" ) );
                        mEditorStack->setCurrentIndex( PAGE_SHAPE );
                        break;
                case SelectionKind::Line:
                        mTypeCaption->setText( tr( "Line" ) );
                        mEditorStack->setCurrentIndex( PAGE_LINE );
                        break;
                case SelectionKind::None:
                case SelectionKind::Multiple:
                default:
                        mTypeCaption->clear();
                        mEditorStack->setCurrentIndex( PAGE_EMPTY );
                        break;
                }

                // Follow the selection: an object with content opens its editor; with nothing to edit,
                // a linked source shows its columns instead
                // Only when the kind of selection changes, so refreshes never pull the person off the tab
                // they chose (e.g. while picking columns with a text object still selected)
                if ( mTabBar && kind != previous )
                {
                        const bool editable = ( kind == SelectionKind::Text || kind == SelectionKind::Barcode || kind == SelectionKind::Image );
                        mTabBar->setCurrentIndex( ( editable || !mHadSource ) ? TAB_OBJECT : TAB_DATA );
                }

                fitScrollBody();
        }


        void ContentPanel::refreshFieldsAndVariables()
        {
                // Clear existing rows
                auto clearHost = []( QWidget* host )
                {
                        auto* l = qobject_cast<QVBoxLayout*>( host->layout() );
                        if ( !l )
                        {
                                return;
                        }
                        while ( QLayoutItem* item = l->takeAt( 0 ) )
                        {
                                if ( QWidget* w = item->widget() )
                                {
                                        w->hide();   // deleteLater() only runs on return to the event loop
                                        w->deleteLater();
                                }
                                delete item;
                        }
                };

                clearHost( mFieldsListHost );
                clearHost( mVariablesListHost );

                if ( !mModel )
                {
                        mFieldsSection->hide();
                        mVariablesSection->hide();
                        syncFieldButtons();
                        return;
                }

                // Merge fields
                const merge::Merge* merge = mModel->merge();
                const QStringList keys = merge ? merge->keys() : QStringList();
                if ( keys.isEmpty() )
                {
                        mFieldsSection->hide();
                }
                else
                {
                        // A long file name elides inside the header; the header stays 300px wide
                        mFieldsSourceLabel->setText( QFontMetrics( mFieldsSourceLabel->font() )
                                                             .elidedText( QFileInfo( merge->source() ).fileName(),
                                                                          Qt::ElideRight, 120 ) );
                        const auto& records = merge->recordList();
                        const merge::Record* firstRec = records.isEmpty() ? nullptr : &records.first();

                        auto* fl = qobject_cast<QVBoxLayout*>( mFieldsListHost->layout() );
                        for ( const QString& key : keys )
                        {
                                const QString previewVal = firstRec ? firstRec->value( key ) : QString();
                                auto* row = new FieldChipRow(
                                        key, previewVal,
                                        [this]( const QString& k ) { emit fieldActivated( k ); },
                                        mFieldsListHost );
                                fl->addWidget( row );
                        }
                        mFieldsSection->show();
                }

                // Variables
                const auto& vars = mModel->constVariables();
                if ( vars.isEmpty() )
                {
                        auto* vl = qobject_cast<QVBoxLayout*>( mVariablesListHost->layout() );
                        auto* hint = new QLabel( tr( "Counters and fixed values you can use as ${name}. None yet." ), mVariablesListHost );
                        hint->setWordWrap( true );
                        hint->setProperty( "role", QStringLiteral( "caption" ) );
                        hint->setContentsMargins( 16, 4, 16, 10 );
                        vl->addWidget( hint );
                        mVariablesSection->show();
                }
                else
                {
                        auto* vl = qobject_cast<QVBoxLayout*>( mVariablesListHost->layout() );
                        for ( const auto& var : vars )
                        {
                                QString info = var.initialValue();
                                if ( var.increment() != model::Variable::Increment::NEVER )
                                {
                                        info += QStringLiteral( " · " ) +
                                                model::Variable::incrementToI18nString( var.increment() ).toLower();
                                }
                                auto* row = new FieldChipRow(
                                        var.name(), info,
                                        [this]( const QString& k ) { emit fieldActivated( k ); },
                                        mVariablesListHost );
                                vl->addWidget( row );
                        }
                        mVariablesSection->show();
                }

                syncFieldButtons();
                fitScrollBody();
        }


        void ContentPanel::syncFieldButtons()
        {
                bool hasSourceCol = false;
                if ( mModel )
                {
                        for ( const QString& c : mModel->sourceColumns() )
                        {
                                if ( !c.trimmed().isEmpty() &&
                                     !model::ColumnMatcher::isControlColumn( c, model::FieldBindings::fieldNames( *mModel ) ) &&
                                     !c.contains( QLatin1Char( '}' ) ) &&
                                     !c.contains( QLatin1Char( ':' ) ) )
                                {
                                        hasSourceCol = true;
                                        break;
                                }
                        }
                }
                const bool hasAny = mModel && ( ( mModel->merge() && !mModel->merge()->keys().isEmpty() ) ||
                                                !mModel->constVariables().isEmpty() ||
                                                hasSourceCol );
                const QString tipDisabled = tr( "No merge fields, data columns or variables" );
                const QString tipEnabled  = tr( "Insert a field, data column or variable" );

                auto apply = [&]( RibbonDropButton* btn, QPushButton* src )
                {
                        if ( !btn )
                        {
                                return;
                        }
                        const bool en = src ? ( src->isEnabled() || hasAny ) : hasAny;
                        btn->setEnabled( en );
                        btn->setToolTip( en ? tipEnabled : tipDisabled );
                };

                apply( mTextFieldBtn, mTextFieldSource );
                apply( mBarcodeFieldBtn, mBarcodeFieldSource );
                apply( mImageFieldBtn, mImageFieldSource );
        }


        void ContentPanel::onThemeChanged()
        {
                const auto& th  = theme::Theme::instance();
                const auto& pal = th.palette();

                setStyleSheet(
                        QStringLiteral(
                                "QWidget[role=\"contentPanelHeader\"] { border-top: 1px solid %1; border-bottom: 1px solid %1; }" )
                                .arg( pal.line.name() ) );
                mDataSignature.clear();
                rebuildDataSection();
                update();
        }


        bool ContentPanel::eventFilter( QObject* watched, QEvent* event )
        {
                // Keep the scroll body exactly as wide as the viewport (the vertical scrollbar
                // takes 12px when it appears) and as tall as its content really needs
                if ( mScroll && event->type() == QEvent::Resize && watched == mScroll->viewport() )
                {
                        if ( QWidget* body = mScroll->widget() )
                        {
                                body->setFixedWidth( mScroll->viewport()->width() );
                        }
                        fitScrollBody();
                }
                return QWidget::eventFilter( watched, event );
        }


        ///
        /// Fit the scroll body to the viewport width and to its content's real height.
        /// QScrollArea only re-computes the body when the viewport resizes, but this panel
        /// rebuilds its rows on a timer and their height-for-width changes: without this,
        /// the body keeps a stale height and the rows squeeze or overflow it.  The layout
        /// is invalidated first so the heights come from the current rows, not from cached
        /// size hints that predate the last rebuild.
        ///
        void ContentPanel::fitScrollBody()
        {
                if ( !mScroll || !mScroll->widget() )
                {
                        return;
                }
                QWidget* body = mScroll->widget();
                QLayout* layout = body->layout();
                if ( layout )
                {
                        layout->invalidate();   // activate() re-reads every nested item's hint
                }
                const int w = mScroll->viewport()->width();
                const int needed = body->heightForWidth( w );   // -1 without a layout
                const int h = qMax( mScroll->viewport()->height(),
                                    qMax( body->minimumSizeHint().height(),
                                          needed > 0 ? needed : 0 ) );
                if ( body->width() != w || body->height() != h )
                {
                        body->resize( w, h );   // Resize runs the layout chain synchronously
                }
                else if ( layout )
                {
                        layout->activate();
                }
        }


        void ContentPanel::paintEvent( QPaintEvent* )
        {
                QPainter p( this );
                const auto& pal = theme::Theme::instance().palette();
                p.fillRect( rect(), pal.panel );
                p.setPen( pal.line );
                p.drawLine( 0, 0, 0, height() );
        }

} // namespace glabels::ribbon
