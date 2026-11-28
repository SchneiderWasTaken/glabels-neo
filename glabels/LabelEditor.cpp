//  LabelEditor.cpp
//
//  Copyright (C) 2013-2026  Jaye Evins <evins@snaught.com>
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


#include "LabelEditor.hpp"

#include "Cursors.hpp"
#include "UndoRedoModel.hpp"
#include "ribbon/ContentPanel.hpp"
#include "theme/Theme.hpp"

#include "model/ColorNode.hpp"
#include "model/ExternalDataSource.hpp"
#include "model/FieldBinding.hpp"
#include "model/FrameCd.hpp"
#include "model/FrameEllipse.hpp"
#include "model/FrameRect.hpp"
#include "model/FrameRound.hpp"
#include "model/Model.hpp"
#include "model/ModelObject.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelBoxObject.hpp"
#include "model/ModelEllipseObject.hpp"
#include "model/ModelImageObject.hpp"
#include "model/ModelLineObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Markup.hpp"
#include "model/RawText.hpp"
#include "model/Settings.hpp"
#include "model/Size.hpp"
#include "model/TextNode.hpp"

#include <QDebug>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QPolygonF>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>

#include <algorithm>
#include <cmath>


//
// Private
//
namespace
{
        const int     nZoomLevels = 11;
        const double  zoomLevels[nZoomLevels] = { 8, 6, 4, 3, 2, 1.5, 1, 0.75, 0.67, 0.50, 0.33 };

        const double  ZOOM_TO_FIT_PAD = 96.0;   // total pixels around the label (48 per side) so it floats in the canvas

        const QColor  shadowColor( 0, 0, 0, 64 );
        const double  shadowOffsetPixels = 4;

        const QColor  labelColor( 255, 255, 255 );
        const QColor  labelOutlineColor( 0, 0, 0 );
        const double  labelOutlineWidthPixels = 1;

        const QColor  gridLineColor( 192, 192, 192 );
        const double  gridLineWidthPixels = 1;

        const QColor  markupLineColor( 240, 99, 99 );
        const double  markupLineWidthPixels = 1;

        const QColor  selectRegionFillColor( 192, 192, 255, 128 );
        const QColor  selectRegionOutlineColor( 0, 0, 255, 128 );
        const double  selectRegionOutlineWidthPixels = 3;


        ///
        /// The field name when a text is exactly one `${field}` token, e.g. "${price}".
        ///
        QString singleTokenField( const QString& text )
        {
                static const QRegularExpression re( QStringLiteral( R"(^\$\{([^}:]+)\}$)" ) );
                const auto m = re.match( text.trimmed() );
                if ( m.hasMatch() )
                {
                        return m.captured( 1 ).trimmed();
                }
                return QString();
        }


        ///
        /// Every field name an object refers to: in text, barcode data, image file names and colors.
        ///
        QSet<QString> objectFieldNames( const glabels::model::ModelObject* object )
        {
                QSet<QString> names;

                auto noteText = [&]( const QString& text )
                {
                        const glabels::model::RawText raw( text );
                        for ( const auto& field : raw.fields() )
                        {
                                names.insert( field.fieldName() );
                        }
                };
                auto noteColor = [&]( const glabels::model::ColorNode& node )
                {
                        if ( node.isField() )
                        {
                                names.insert( node.key() );
                        }
                };

                noteText( object->text() );
                noteText( object->bcData() );
                if ( object->filenameNode().isField() )
                {
                        names.insert( object->filenameNode().data() );
                }
                noteColor( object->textColorNode() );
                noteColor( object->lineColorNode() );
                noteColor( object->fillColorNode() );
                noteColor( object->bcColorNode() );
                noteColor( object->shadowColorNode() );

                return names;
        }
}


namespace glabels
{

        ///
        /// Constructor
        ///
        LabelEditor::LabelEditor( QScrollArea* scrollArea, QWidget* parent )
                : QWidget(parent), mScrollArea(scrollArea)
        {
                mModel              = nullptr;
                mUndoRedoModel      = nullptr;

                mZoom               = 1;
                mZoomToFitFlag      = false;
                mScale              = 1;
                mMarkupVisible      = true;
                mGridVisible        = true;

                mState = IdleState;

                mSelectRegionVisible  = false;
                mMoveAppliedDx        = 0.0;
                mMoveAppliedDy        = 0.0;
                mResizeObject         = nullptr;
                mResizeHandleLocation = model::Handle::NULL_HANDLE;
                mResizeHonorAspect    = false;
                mCreateObjectType     = Box;
                mCreateObject         = nullptr;

                setMouseTracking( true );
                setFocusPolicy(Qt::StrongFocus);
                setAcceptDrops( true );

                connect( model::Settings::instance(), SIGNAL(changed()), this, SLOT(onSettingsChanged()) );
                connect( &theme::Theme::instance(), &theme::Theme::changed,
                         this, QOverload<>::of( &QWidget::update ) );
                onSettingsChanged();
        }


        ///
        /// Zoom property
        ///
        double
        LabelEditor::zoom() const
        {
                return mZoom;
        }


        ///
        /// Current pixels-per-point scale factor
        ///
        double
        LabelEditor::scale() const
        {
                return mScale;
        }


        ///
        /// Map a label point (pt) to widget coordinates (px)
        ///
        QPointF
        LabelEditor::labelToWidget( const QPointF& labelPt ) const
        {
                QTransform transform;
                transform.scale( mScale, mScale );
                transform.translate( mX0.pt(), mY0.pt() );
                return transform.map( labelPt );
        }


        ///
        /// Active snap result (empty when no snap is active)
        ///
        const SnapResult&
        LabelEditor::activeSnap() const
        {
                return mActiveSnap;
        }


        ///
        /// Markup visible? property
        ///
        bool
        LabelEditor::markupVisible() const
        {
                return mMarkupVisible;
        }


        ///
        /// Grid visible? property
        ///
        bool
        LabelEditor::qridVisible() const
        {
                return mGridVisible;
        }


        ///
        /// Model Parameter Setter
        ///
        void
        LabelEditor::setModel( model::Model* model, UndoRedoModel* undoRedoModel )
        {
                mModel = model;
                mUndoRedoModel = undoRedoModel;

                if ( model )
                {
                        zoomToFit();

                        connect( model, SIGNAL(changed()), this, SLOT(update()) );
                        connect( model, SIGNAL(selectionChanged()), this, SLOT(update()) );
                        connect( model, SIGNAL(fillRowsChanged()), this, SLOT(update()) );
                        connect( model, SIGNAL(sizeChanged()), this, SLOT(onModelSizeChanged()) );

                        update();
                }
        }


        ///
        /// Grid Visibility Parameter Setter
        ///
        void
        LabelEditor::setGridVisible( bool visibleFlag )
        {
                mGridVisible = visibleFlag;
                update();
        }


        ///
        /// Markup Visibility Parameter Setter
        ///
        void
        LabelEditor::setMarkupVisible( bool visibleFlag )
        {
                mMarkupVisible = visibleFlag;
                update();
        }


        ///
        /// Zoom In "One Notch"
        ///
        void
        LabelEditor::zoomIn()
        {
                // Find closest standard zoom level to our current zoom
                // Start with 2nd largest scale
                int i_min = 1;
                double dist_min = qFabs( zoomLevels[1] - mZoom );

                for ( int i = 2; i < nZoomLevels; i++ )
                {
                        double dist = qFabs( zoomLevels[i] - mZoom );
                        if ( dist < dist_min )
                        {
                                i_min = i;
                                dist_min = dist;
                        }
                }

                // Zoom in one notch
                setZoomReal( zoomLevels[i_min-1], false );
        }


        ///
        /// Zoom Out "One Notch"
        ///
        void
        LabelEditor::zoomOut()
        {
                // Find closest standard zoom level to our current zoom
                // Start with largest scale, end on 2nd smallest
                int i_min = 0;
                double dist_min = qFabs( zoomLevels[0] - mZoom );

                for ( int i = 1; i < (nZoomLevels-1); i++ )
                {
                        double dist = qFabs( zoomLevels[i] - mZoom );
                        if ( dist < dist_min )
                        {
                                i_min = i;
                                dist_min = dist;
                        }
                }

                // Zoom out one notch
                setZoomReal( zoomLevels[i_min+1], false );
        }


        ///
        /// Zoom To 1:1 Scale
        ///
        void
        LabelEditor::zoom1To1()
        {
                setZoomReal( 1.0, false );
        }


        ///
        /// Zoom To Fit
        ///
        void
        LabelEditor::zoomToFit()
        {
                double wPixels = mScrollArea->maximumViewportSize().width();
                double hPixels = mScrollArea->maximumViewportSize().height();

                double x_scale = ( wPixels - ZOOM_TO_FIT_PAD ) / mModel->w().pt();
                double y_scale = ( hPixels - ZOOM_TO_FIT_PAD ) / mModel->h().pt();
                double newZoom = qMin( x_scale, y_scale ) * model::PTS_PER_INCH / physicalDpiX();

                // Limits
                newZoom = qMin( newZoom, zoomLevels[0] );
                newZoom = qMax( newZoom, zoomLevels[nZoomLevels-1] );

                setZoomReal( newZoom, true );
        }


        ///
        /// Is Zoom at Maximum?
        ///
        bool
        LabelEditor::isZoomMax() const
        {
                return mZoom >= zoomLevels[0];
        }


        ///
        /// Is Zoom at Minimum?
        ///
        bool
        LabelEditor::isZoomMin() const
        {
                return mZoom <= zoomLevels[nZoomLevels-1];
        }


        ///
        /// Set Zoom to Value
        ///
        void
        LabelEditor::setZoomReal( double zoom, bool zoomToFitFlag )
        {
                mZoom          = zoom;
                mZoomToFitFlag = zoomToFitFlag;

                /* Actual scale depends on DPI of display (assume DpiX == DpiY). */
                mScale = zoom * physicalDpiX() / model::PTS_PER_INCH;

                setMinimumSize( mScale*mModel->w().pt() + ZOOM_TO_FIT_PAD,
                                mScale*mModel->h().pt() + ZOOM_TO_FIT_PAD );

                /* Adjust origin to center label in widget. */
                mX0 = (width()/mScale - mModel->w()) / 2;
                mY0 = (height()/mScale - mModel->h()) / 2;

                update();

                emit zoomChanged();
        }


        ///
        /// Arrow mode (normal mode)
        ///
        void
        LabelEditor::arrowMode()
        {
                setCursor( Qt::ArrowCursor );

                clearActiveSnap();
                mState = IdleState;
        }


        ///
        /// Create box mode
        ///
        void
        LabelEditor::createBoxMode()
        {
                setCursor( Cursors::Box() );

                mCreateObjectType = Box;
                mState = CreateIdle;
        }


        ///
        /// Create ellipse mode
        ///
        void
        LabelEditor::createEllipseMode()
        {
                setCursor( Cursors::Ellipse() );

                mCreateObjectType = Ellipse;
                mState = CreateIdle;
        }


        ///
        /// Create image mode
        ///
        void
        LabelEditor::createImageMode()
        {
                setCursor( Cursors::Image() );

                mCreateObjectType = Image;
                mState = CreateIdle;
        }


        ///
        /// Create line mode
        ///
        void
        LabelEditor::createLineMode()
        {
                setCursor( Cursors::Line() );

                mCreateObjectType = Line;
                mState = CreateIdle;
        }


        ///
        /// Create text mode
        ///
        void
        LabelEditor::createTextMode()
        {
                setCursor( Cursors::Text() );

                mCreateObjectType = Text;
                mState = CreateIdle;
        }


        ///
        /// Create barcode mode
        ///
        void
        LabelEditor::createBarcodeMode()
        {
                setCursor( Cursors::Barcode() );

                mCreateObjectType = Barcode;
                mState = CreateIdle;
        }


        ///
        /// Resize Event Handler
        ///
        void
        LabelEditor::resizeEvent( QResizeEvent *event )
        {
                if ( mModel )
                {
                        if ( mZoomToFitFlag )
                        {
                                zoomToFit();
                        }
                        else
                        {
                                /* Re-adjust origin to center label in widget. */
                                mX0 = (width()/mScale - mModel->w()) / 2;
                                mY0 = (height()/mScale - mModel->h()) / 2;

                                update();
                        }
                }
        }


        ///
        /// Mouse Button Press Event Handler
        ///
        void
        LabelEditor::mousePressEvent( QMouseEvent* event )
        {
                if ( mModel )
                {
                        /*
                         * Transform to label coordinates
                         */
                        QTransform transform;

                        transform.scale( mScale, mScale );
                        transform.translate( mX0.pt(), mY0.pt() );

                        QPointF pWorld = transform.inverted().map( event->pos() );
                        model::Distance xWorld = model::Distance::pt( pWorld.x() );
                        model::Distance yWorld = model::Distance::pt( pWorld.y() );

                        mLastCursorWidgetPos = event->position();
                        mLastRawWorldX       = xWorld;
                        mLastRawWorldY       = yWorld;


                        if ( event->button() & Qt::LeftButton )
                        {
                                //
                                // LEFT BUTTON
                                //
                                switch (mState)
                                {

                                case IdleState:
                                {
                                        model::ModelObject* object = nullptr;
                                        auto& handle = mModel->handleAt( mScale, xWorld, yWorld );

                                        if ( mModel->isSelectionAtomic() && !handle.isNull() )
                                        {
                                                //
                                                // Start an object resize
                                                //
                                                mResizeObject = handle.owner();
                                                mResizeHandleLocation = handle.location();
                                                mResizeHonorAspect = event->modifiers() & Qt::ControlModifier;
                                                if ( mResizeObject->lockAspectRatio() )
                                                {
                                                        mResizeHonorAspect = !mResizeHonorAspect;
                                                }

                                                mActiveSnap = {};
                                                mState = ArrowResize;
                                        }
                                        else if ( (object = mModel->objectAt( mScale, xWorld, yWorld )) != nullptr )
                                        {
                                                //
                                                // Start a Move Selection (adjusting selection if necessary)
                                                //
                                                if ( event->modifiers() & Qt::ControlModifier )
                                                {
                                                        if ( object->isSelected() )
                                                        {
                                                                // Un-selecting a selected item
                                                                mModel->unselectObject( object );
                                                        }
                                                        else
                                                        {
                                                                // Add to current selection
                                                                mModel->selectObject( object );
                                                        }
                                                }
                                                else
                                                {
                                                        if ( !object->isSelected() )
                                                        {
                                                                // Replace current selection with this object
                                                                mModel->unselectAll();
                                                                mModel->selectObject( object );
                                                        }
                                                }

                                                mMoveStartX      = xWorld;
                                                mMoveStartY      = yWorld;
                                                mMoveAppliedDx   = 0.0;
                                                mMoveAppliedDy   = 0.0;
                                                mMoveStartBounds = selectionSnapBounds();
                                                mActiveSnap      = {};

                                                mState = ArrowMove;
                                        }
                                        else
                                        {
                                                //
                                                // Start a Select Region
                                                //
                                                if ( !(event->modifiers() & Qt::ControlModifier) )
                                                {
                                                        mModel->unselectAll();
                                                }

                                                mSelectRegionVisible = true;
                                                mSelectRegion.setX1( xWorld );
                                                mSelectRegion.setY1( yWorld );
                                                mSelectRegion.setX2( xWorld );
                                                mSelectRegion.setY2( yWorld );

                                                mState = ArrowSelectRegion;
                                                update();
                                        }
                                }
                                break;


                                case CreateIdle:
                                {
                                        switch ( mCreateObjectType )
                                        {
                                        case Box:
                                                mCreateObject = new model::ModelBoxObject();
                                                break;
                                        case Ellipse:
                                                mCreateObject = new model::ModelEllipseObject();
                                                break;
                                        case Line:
                                                mCreateObject = new model::ModelLineObject();
                                                break;
                                        case Image:
                                                mCreateObject = new model::ModelImageObject();
                                                break;
                                        case Text:
                                                mCreateObject = new model::ModelTextObject();
                                                mCreateObject->setText( tr( "New Text" ) );
                                                break;
                                        case Barcode:
                                                mCreateObject = new model::ModelBarcodeObject();
                                                mCreateObject->setBcData( mCreateObject->bcStyle().defaultDigits() );
                                                break;
                                        default:
                                                qDebug() << "LabelEditor::mousePressEvent: Invalid creation type. Should not happen!";
                                                break;
                                        }

                                        mCreateObject->setPosition( xWorld, yWorld );
                                        mCreateObject->setSize( 0, 0 );
                                        mModel->addObject( mCreateObject );

                                        mModel->unselectAll();
                                        mModel->selectObject( mCreateObject );

                                        mCreateX0 = xWorld;
                                        mCreateY0 = yWorld;
                                        mActiveSnap = {};

                                        mState = CreateDrag;
                                }
                                break;


                                default:
                                {
                                        qDebug() << "LabelEditor::mousePressEvent: Invalid state. Should not happen!";
                                }
                                break;

                                }

                        }
                        else if ( event->button() & Qt::RightButton )
                        {
                                //
                                // RIGHT BUTTON
                                //
                                if ( mState == IdleState )
                                {
                                        emit contextMenuActivate( model::Point( xWorld, yWorld ) );
                                }
                        }
                }
        }


        ///
        /// Mouse Movement Event Handler
        ///
        void
        LabelEditor::mouseMoveEvent( QMouseEvent* event )
        {
                if ( mModel )
                {
                        /*
                         * Transform to label coordinates
                         */
                        QTransform transform;

                        transform.scale( mScale, mScale );
                        transform.translate( mX0.pt(), mY0.pt() );

                        QPointF pWorld = transform.inverted().map( event->pos() );
                        model::Distance xWorld = model::Distance::pt( pWorld.x() );
                        model::Distance yWorld = model::Distance::pt( pWorld.y() );

                        mLastCursorWidgetPos = event->position();
                        mLastRawWorldX       = xWorld;
                        mLastRawWorldY       = yWorld;
                        const bool bypassSnap = ( event->modifiers() & Qt::AltModifier ) != 0;


                        /*
                         * Emit signal regardless of mode
                         */
                        emit pointerMoved( model::Point( xWorld, yWorld ) );


                        /*
                         * Handle event as appropriate for state
                         */
                        switch (mState)
                        {

                        case IdleState:
                                if ( mModel->isSelectionAtomic() &&
                                     !mModel->handleAt( mScale, xWorld, yWorld ).isNull() )
                                {
                                        setCursor( Cursors::Crosshair() );
                                }
                                else if ( mModel->objectAt( mScale, xWorld, yWorld ) )
                                {
                                        setCursor( Cursors::Move() );
                                }
                                else
                                {
                                        setCursor( Qt::ArrowCursor );
                                }
                                break;

                        case ArrowSelectRegion:
                                mSelectRegion.setX2( xWorld );
                                mSelectRegion.setY2( yWorld );
                                update();
                                break;

                        case ArrowMove:
                                applyMoveMotion( xWorld, yWorld, bypassSnap );
                                break;

                        case ArrowResize:
                                mUndoRedoModel->checkpoint( tr("Resize") );
                                handleResizeMotion( xWorld, yWorld, bypassSnap );
                                break;

                        case CreateIdle:
                                break;

                        case CreateDrag:
                                applyCreateDragMotion( xWorld, yWorld, bypassSnap );
                                break;

                        default:
                                qDebug() << "LabelEditor::mouseMoveEvent: Invalid state. Should not happen!";
                                break;

                        }
                }
        }


        ///
        /// Mouse Button Release Event Handler
        ///
        void
        LabelEditor::mouseReleaseEvent( QMouseEvent* event )
        {
                if ( mModel )
                {
                        /*
                         * Transform to label coordinates
                         */
                        QTransform transform;

                        transform.scale( mScale, mScale );
                        transform.translate( mX0.pt(), mY0.pt() );

                        QPointF pWorld = transform.inverted().map( event->pos() );
                        model::Distance xWorld = model::Distance::pt( pWorld.x() );
                        model::Distance yWorld = model::Distance::pt( pWorld.y() );


                        if ( event->button() & Qt::LeftButton )
                        {
                                //
                                // LEFT BUTTON Release
                                //
                                switch (mState)
                                {

                                case ArrowResize:
                                        mState = IdleState;
                                        clearActiveSnap();
                                        break;

                                case ArrowSelectRegion:
                                        mSelectRegionVisible = false;
                                        mSelectRegion.setX2( xWorld );
                                        mSelectRegion.setY2( yWorld );

                                        mModel->selectRegion( mSelectRegion );

                                        mState = IdleState;
                                        update();
                                        break;

                                case CreateDrag:
                                        if ( (fabs(mCreateObject->w()) < 4) && (fabs(mCreateObject->h()) < 4) )
                                        {
                                                mCreateObject->setPosition( mCreateX0, mCreateY0 );
                                                switch (mCreateObjectType)
                                                {
                                                case Text:
                                                        mCreateObject->setSize( 72, 36 );
                                                        break;
                                                case Barcode:
                                                        mCreateObject->setSize( 72, 36 );
                                                        break;
                                                case Line:
                                                        mCreateObject->setSize( 72, 0 );
                                                        break;
                                                default:
                                                        mCreateObject->setSize( 72, 72 );
                                                        break;
                                                }

                                                const bool bypassSnap = ( event->modifiers() & Qt::AltModifier ) != 0;
                                                if ( !bypassSnap )
                                                {
                                                        const SnapContext ctx = buildSnapContext( false, mCreateObject );
                                                        const SnapResult snap = SnapEngine::snapCenter(
                                                                objectSnapBounds( mCreateObject ), ctx );
                                                        if ( snap.snappedX || snap.snappedY )
                                                        {
                                                                mCreateObject->setPosition(
                                                                        mCreateObject->x0() + model::Distance::pt( snap.dx ),
                                                                        mCreateObject->y0() + model::Distance::pt( snap.dy ) );
                                                        }
                                                }
                                        }

                                        setCursor( Qt::ArrowCursor );
                                        mState = IdleState;
                                        clearActiveSnap();
                                        break;

                                default:
                                        mState = IdleState;
                                        clearActiveSnap();
                                        break;

                                }

                        }
                }
        }


        ///
        /// Leave Event Handler
        ///
        void
        LabelEditor::leaveEvent( QEvent* event )
        {
                if ( mModel )
                {
                        emit pointerExited();
                }
        }


        ///
        /// Compute axis-aligned bounding box of a model object (in label pt)
        ///
        QRectF
        LabelEditor::objectSnapBounds( const model::ModelObject* object )
        {
                if ( !object )
                {
                        return {};
                }
                const QPointF origin( object->x0().pt(), object->y0().pt() );
                if ( dynamic_cast<const model::ModelLineObject*>( object ) )
                {
                        return SnapEngine::lineBoundingBox(
                                QPointF( 0.0, 0.0 ),
                                QPointF( object->w().pt(), object->h().pt() ),
                                object->matrix(),
                                origin );
                }
                return SnapEngine::rotatedBoundingBox(
                        QRectF( 0.0, 0.0, object->w().pt(), object->h().pt() ),
                        object->matrix(),
                        origin );
        }


        ///
        /// Lowercase object type name for snap captions ("Edge of text", etc.)
        ///
        QString
        LabelEditor::objectSnapTypeName( const model::ModelObject* object )
        {
                if ( dynamic_cast<const model::ModelTextObject*>( object ) )
                {
                        return tr( "text" );
                }
                if ( dynamic_cast<const model::ModelBoxObject*>( object ) )
                {
                        return tr( "box" );
                }
                if ( dynamic_cast<const model::ModelEllipseObject*>( object ) )
                {
                        return tr( "ellipse" );
                }
                if ( dynamic_cast<const model::ModelLineObject*>( object ) )
                {
                        return tr( "line" );
                }
                if ( dynamic_cast<const model::ModelImageObject*>( object ) )
                {
                        return tr( "image" );
                }
                if ( dynamic_cast<const model::ModelBarcodeObject*>( object ) )
                {
                        return tr( "barcode" );
                }
                return tr( "object" );
        }


        ///
        /// Extract safe-area inset from the active template frame's margin markup
        ///
        SnapInset
        LabelEditor::safeAreaInset() const
        {
                if ( !mModel || !mModel->frame() )
                {
                        return {};
                }
                for ( const auto& markup : mModel->frame()->markups() )
                {
                        if ( const auto* mm = dynamic_cast<const model::MarkupMargin*>( markup.get() ) )
                        {
                                double mx = mm->xSize().pt();
                                double my = mm->ySize().pt();
                                if ( mModel->rotate() )
                                {
                                        std::swap( mx, my );
                                }
                                return { mx, my };
                        }
                }
                return { 0.0, 0.0 };
        }


        ///
        /// Build a SnapContext for the current model, settings and zoom scale
        ///
        SnapContext
        LabelEditor::buildSnapContext( bool excludeSelected,
                                       const model::ModelObject* excludeObject ) const
        {
                SnapContext ctx;
                if ( !mModel )
                {
                        return ctx;
                }
                ctx.labelSize = QSizeF( mModel->w().pt(), mModel->h().pt() );
                ctx.safeInset = safeAreaInset();
                ctx.options.objects  = model::Settings::snapObjects();
                ctx.options.center   = model::Settings::snapCenter();
                ctx.options.safeArea = model::Settings::snapSafeArea();
                ctx.tolerance = SnapEngine::toleranceForScale( mScale );

                if ( ctx.options.objects )
                {
                        for ( const model::ModelObject* obj : mModel->objectList() )
                        {
                                if ( !obj || obj == excludeObject )
                                {
                                        continue;
                                }
                                if ( excludeSelected && obj->isSelected() )
                                {
                                        continue;
                                }
                                ctx.targets.push_back( { objectSnapBounds( obj ), objectSnapTypeName( obj ) } );
                        }
                }
                return ctx;
        }


        ///
        /// Combined axis-aligned bounding box of all selected objects
        ///
        QRectF
        LabelEditor::selectionSnapBounds() const
        {
                QRectF bounds;
                if ( !mModel )
                {
                        return bounds;
                }
                bool first = true;
                for ( const model::ModelObject* obj : mModel->objectList() )
                {
                        if ( !obj || !obj->isSelected() )
                        {
                                continue;
                        }
                        const QRectF r = objectSnapBounds( obj );
                        bounds = first ? r : bounds.united( r );
                        first = false;
                }
                return bounds;
        }


        ///
        /// Clear active snap guides and repaint if any were visible
        ///
        void
        LabelEditor::clearActiveSnap()
        {
                if ( !mActiveSnap.guides.isEmpty() || mActiveSnap.snappedX || mActiveSnap.snappedY )
                {
                        mActiveSnap = {};
                        update();
                }
        }


        ///
        /// Handle move drag motion with optional snapping
        ///
        void
        LabelEditor::applyMoveMotion( model::Distance xWorld,
                                      model::Distance yWorld,
                                      bool            bypassSnap )
        {
                const double rawDx = ( xWorld - mMoveStartX ).pt();
                const double rawDy = ( yWorld - mMoveStartY ).pt();

                if ( !bypassSnap && !mMoveStartBounds.isNull() )
                {
                        const SnapContext ctx = buildSnapContext( true );
                        if ( ctx.options.anyEnabled() )
                        {
                                const QRectF candidate = mMoveStartBounds.translated( rawDx, rawDy );
                                mActiveSnap = SnapEngine::snapMove( candidate, ctx );
                        }
                        else
                        {
                                mActiveSnap = {};
                        }
                }
                else
                {
                        mActiveSnap = {};
                }

                const double targetDx = rawDx + mActiveSnap.dx;
                const double targetDy = rawDy + mActiveSnap.dy;
                const double stepDx   = targetDx - mMoveAppliedDx;
                const double stepDy   = targetDy - mMoveAppliedDy;

                mUndoRedoModel->checkpoint( tr("Move") );
                if ( stepDx != 0.0 || stepDy != 0.0 )
                {
                        mModel->moveSelection( model::Distance::pt( stepDx ),
                                               model::Distance::pt( stepDy ) );
                        mMoveAppliedDx = targetDx;
                        mMoveAppliedDy = targetDy;
                }
                update();
        }


        ///
        /// Handle create-drag motion with optional snapping
        ///
        void
        LabelEditor::applyCreateDragMotion( model::Distance xWorld,
                                            model::Distance yWorld,
                                            bool            bypassSnap )
        {
                if ( !bypassSnap )
                {
                        const SnapContext ctx = buildSnapContext( false, mCreateObject );
                        if ( ctx.options.anyEnabled() )
                        {
                                mActiveSnap = SnapEngine::snapPoint( QPointF( xWorld.pt(), yWorld.pt() ), ctx );
                        }
                        else
                        {
                                mActiveSnap = {};
                        }
                }
                else
                {
                        mActiveSnap = {};
                }

                const model::Distance xSnapped = xWorld + model::Distance::pt( mActiveSnap.dx );
                const model::Distance ySnapped = yWorld + model::Distance::pt( mActiveSnap.dy );

                switch (mCreateObjectType)
                {
                case Box:
                case Ellipse:
                case Image:
                case Text:
                case Barcode:
                        mCreateObject->setPosition( min( xSnapped, mCreateX0 ),
                                                    min( ySnapped, mCreateY0 ) );
                        mCreateObject->setSize( max(xSnapped,mCreateX0) - min(xSnapped,mCreateX0),
                                                max(ySnapped,mCreateY0) - min(ySnapped,mCreateY0) );
                        break;
                case Line:
                        mCreateObject->setSize( xSnapped - mCreateX0, ySnapped - mCreateY0 );
                        break;
                default:
                        qDebug() << "LabelEditor::applyCreateDragMotion: Invalid creation mode. Should not happen!";
                        break;
                }
                update();
        }


        ///
        /// Handle resize motion
        ///
        void
        LabelEditor::handleResizeMotion( model::Distance xWorld,
                                         model::Distance yWorld,
                                         bool            bypassSnap )
        {
                if ( !bypassSnap )
                {
                        const SnapContext ctx = buildSnapContext( false, mResizeObject );
                        if ( ctx.options.anyEnabled() )
                        {
                                if ( mResizeHandleLocation == model::Handle::P1 ||
                                     mResizeHandleLocation == model::Handle::P2 )
                                {
                                        mActiveSnap = SnapEngine::snapPoint(
                                                QPointF( xWorld.pt(), yWorld.pt() ), ctx );
                                        xWorld += model::Distance::pt( mActiveSnap.dx );
                                        yWorld += model::Distance::pt( mActiveSnap.dy );
                                }
                                else
                                {
                                        // Map local dragged edge normals into world SnapEdges
                                        const QTransform mat = mResizeObject->matrix();
                                        auto addWorldEdgeForLocalNormal = [&]( double nx, double ny, SnapEdges& edges )
                                        {
                                                const double wx = mat.m11() * nx + mat.m21() * ny;
                                                const double wy = mat.m12() * nx + mat.m22() * ny;
                                                if ( wx < -1e-6 ) edges |= SnapEdge::Left;
                                                if ( wx >  1e-6 ) edges |= SnapEdge::Right;
                                                if ( wy < -1e-6 ) edges |= SnapEdge::Top;
                                                if ( wy >  1e-6 ) edges |= SnapEdge::Bottom;
                                        };

                                        SnapEdges draggedEdges = SnapEdge::None;
                                        switch ( mResizeHandleLocation )
                                        {
                                        case model::Handle::NW:
                                                addWorldEdgeForLocalNormal( -1,  0, draggedEdges );
                                                addWorldEdgeForLocalNormal(  0, -1, draggedEdges );
                                                break;
                                        case model::Handle::N:
                                                addWorldEdgeForLocalNormal(  0, -1, draggedEdges );
                                                break;
                                        case model::Handle::NE:
                                                addWorldEdgeForLocalNormal(  1,  0, draggedEdges );
                                                addWorldEdgeForLocalNormal(  0, -1, draggedEdges );
                                                break;
                                        case model::Handle::E:
                                                addWorldEdgeForLocalNormal(  1,  0, draggedEdges );
                                                break;
                                        case model::Handle::SE:
                                                addWorldEdgeForLocalNormal(  1,  0, draggedEdges );
                                                addWorldEdgeForLocalNormal(  0,  1, draggedEdges );
                                                break;
                                        case model::Handle::S:
                                                addWorldEdgeForLocalNormal(  0,  1, draggedEdges );
                                                break;
                                        case model::Handle::SW:
                                                addWorldEdgeForLocalNormal( -1,  0, draggedEdges );
                                                addWorldEdgeForLocalNormal(  0,  1, draggedEdges );
                                                break;
                                        case model::Handle::W:
                                                addWorldEdgeForLocalNormal( -1,  0, draggedEdges );
                                                break;
                                        default:
                                                break;
                                        }

                                        // Compute provisional world bounding box at raw (xWorld, yWorld)
                                        QPointF pl( xWorld.pt(), yWorld.pt() );
                                        pl -= QPointF( mResizeObject->x0().pt(), mResizeObject->y0().pt() );
                                        pl = mat.inverted().map( pl );

                                        const double cx2 = mResizeObject->w().pt();
                                        const double cy2 = mResizeObject->h().pt();
                                        double cw = cx2;
                                        double ch = cy2;
                                        double cx0 = 0.0;
                                        double cy0 = 0.0;
                                        switch ( mResizeHandleLocation )
                                        {
                                        case model::Handle::NW: cw = std::max( cx2 - pl.x(), 0.0 ); ch = std::max( cy2 - pl.y(), 0.0 ); cx0 = cx2 - cw; cy0 = cy2 - ch; break;
                                        case model::Handle::N:  ch = std::max( cy2 - pl.y(), 0.0 ); cy0 = cy2 - ch; break;
                                        case model::Handle::NE: cw = std::max( pl.x(), 0.0 );       ch = std::max( cy2 - pl.y(), 0.0 ); cy0 = cy2 - ch; break;
                                        case model::Handle::E:  cw = std::max( pl.x(), 0.0 );       break;
                                        case model::Handle::SE: cw = std::max( pl.x(), 0.0 );       ch = std::max( pl.y(), 0.0 ); break;
                                        case model::Handle::S:  ch = std::max( pl.y(), 0.0 );       break;
                                        case model::Handle::SW: cw = std::max( cx2 - pl.x(), 0.0 ); ch = std::max( pl.y(), 0.0 ); cx0 = cx2 - cw; break;
                                        case model::Handle::W:  cw = std::max( cx2 - pl.x(), 0.0 ); cx0 = cx2 - cw; break;
                                        default: break;
                                        }

                                        const QPointF candOrigin = mat.map( QPointF( cx0, cy0 ) )
                                                                 + QPointF( mResizeObject->x0().pt(), mResizeObject->y0().pt() );
                                        const QRectF candBox = SnapEngine::rotatedBoundingBox(
                                                QRectF( 0.0, 0.0, cw, ch ), mat, candOrigin );

                                        mActiveSnap = SnapEngine::snapResize( candBox, draggedEdges, ctx );
                                        xWorld += model::Distance::pt( mActiveSnap.dx );
                                        yWorld += model::Distance::pt( mActiveSnap.dy );
                                }
                        }
                        else
                        {
                                mActiveSnap = {};
                        }
                }
                else
                {
                        mActiveSnap = {};
                }

                QPointF p( xWorld.pt(), yWorld.pt() );

                /*
                 * Change point to object relative coordinates
                 */
                p -= QPointF( mResizeObject->x0().pt(), mResizeObject->y0().pt() );
                p = mResizeObject->matrix().inverted().map( p );

                /*
                 * Initialize origin and 2 corners in object relative coordinates.
                 */
                double x0 = 0.0;
                double y0 = 0.0;

                double x1 = 0.0;
                double y1 = 0.0;

                double x2 = mResizeObject->w().pt();
                double y2 = mResizeObject->h().pt();

                /*
                 * Calculate new size
                 */
                double w = 0.0;
                double h = 0.0;
                switch ( mResizeHandleLocation )
                {
                case model::Handle::NW:
                        w = std::max( x2 - p.x(), 0.0 );
                        h = std::max( y2 - p.y(), 0.0 );
                        break;
                case model::Handle::N:
                        w = x2 - x1;
                        h = std::max( y2 - p.y(), 0.0 );
                        break;
                case model::Handle::NE:
                        w = std::max( p.x() - x1, 0.0 );
                        h = std::max( y2 - p.y(), 0.0 );
                        break;
                case model::Handle::E:
                        w = std::max( p.x() - x1, 0.0 );
                        h = y2 - y1;
                        break;
                case model::Handle::SE:
                        w = std::max( p.x() - x1, 0.0 );
                        h = std::max( p.y() - y1, 0.0 );
                        break;
                case model::Handle::S:
                        w = x2 - x1;
                        h = std::max( p.y() - y1, 0.0 );
                        break;
                case model::Handle::SW:
                        w = std::max( x2 - p.x(), 0.0 );
                        h = std::max( p.y() - y1, 0.0 );
                        break;
                case model::Handle::W:
                        w = std::max( x2 - p.x(), 0.0 );
                        h = y2 - y1;
                        break;
                case model::Handle::P1:
                        x1 = p.x();
                        y1 = p.y();
                        w  = x2 - p.x();
                        h  = y2 - p.y();
                        x0 = x0 + x1;
                        y0 = y0 + y1;
                        break;
                case model::Handle::P2:
                        w  = p.x() - x1;
                        h  = p.y() - y1;
                        x0 = x0 + x1;
                        y0 = y0 + y1;
                        break;
                default:
                        qDebug() << "LabelEditor::handleResizeMotion: Invalid Handle Location. Should not happen!";
                }

                /*
                 * Set size
                 */
                if ( !(mResizeHandleLocation == model::Handle::P1) && !(mResizeHandleLocation == model::Handle::P2) )
                {
                        if ( mResizeHonorAspect )
                        {
                                switch ( mResizeHandleLocation )
                                {
                                case model::Handle::E:
                                case model::Handle::W:
                                        mResizeObject->setWHonorAspect( model::Distance::pt(w) );
                                        break;
                                case model::Handle::N:
                                case model::Handle::S:
                                        mResizeObject->setHHonorAspect( model::Distance::pt(h) );
                                        break;
                                default:
                                        mResizeObject->setSizeHonorAspect( model::Distance::pt(w),
                                                                           model::Distance::pt(h) );
                                        break;
                                }
                        }
                        else
                        {
                                mResizeObject->setSize( model::Distance::pt(w),
                                                        model::Distance::pt(h) );
                        }

                        /*
                         * Adjust origin, if needed.
                         */
                        switch ( mResizeHandleLocation )
                        {
                        case model::Handle::NW:
                                x0 += x2 - mResizeObject->w().pt();
                                y0 += y2 - mResizeObject->h().pt();
                                break;
                        case model::Handle::N:
                        case model::Handle::NE:
                                y0 += y2 - mResizeObject->h().pt();
                                break;
                        case model::Handle::W:
                        case model::Handle::SW:
                                x0 += x2 - mResizeObject->w().pt();
                                break;
                        default:
                                break;
                        }
                }
                else
                {
                        mResizeObject->setSize( model::Distance::pt(w),
                                                model::Distance::pt(h) );
                }

                /*
                 * Put new origin back into world coordinates and set.
                 */
                QPointF p0( x0, y0 );
                p0 = mResizeObject->matrix().map( p0 );
                p0 += QPointF( mResizeObject->x0().pt(), mResizeObject->y0().pt() );
                mResizeObject->setPosition( model::Distance::pt(p0.x()),
                                            model::Distance::pt(p0.y()) );
                update();
        }


        ///
        /// Key Press Event Handler
        void
        LabelEditor::keyPressEvent( QKeyEvent* event )
        {
                if ( event->key() == Qt::Key_Alt &&
                     ( mState == ArrowMove || mState == ArrowResize || mState == CreateDrag ) )
                {
                        if ( mState == ArrowMove )
                        {
                                applyMoveMotion( mLastRawWorldX, mLastRawWorldY, true );
                        }
                        else if ( mState == ArrowResize )
                        {
                                handleResizeMotion( mLastRawWorldX, mLastRawWorldY, true );
                        }
                        else if ( mState == CreateDrag )
                        {
                                applyCreateDragMotion( mLastRawWorldX, mLastRawWorldY, true );
                        }
                        event->accept();
                        return;
                }

                if ( mState == IdleState )
                {
                        switch (event->key())
                        {

                        case Qt::Key_Left:
                                mUndoRedoModel->checkpoint( tr("Move") );
                                mModel->moveSelection( -mStepSize, model::Distance(0) );
                                break;

                        case Qt::Key_Up:
                                mUndoRedoModel->checkpoint( tr("Move") );
                                mModel->moveSelection( model::Distance(0), -mStepSize );
                                break;

                        case Qt::Key_Right:
                                mUndoRedoModel->checkpoint( tr("Move") );
                                mModel->moveSelection( mStepSize, model::Distance(0) );
                                break;

                        case Qt::Key_Down:
                                mUndoRedoModel->checkpoint( tr("Move") );
                                mModel->moveSelection( model::Distance(0), mStepSize );
                                break;

                        case Qt::Key_Delete:
                                mUndoRedoModel->checkpoint( tr("Delete") );
                                mModel->deleteSelection();
                                setCursor( Qt::ArrowCursor );
                                break;

                        default:
                                QWidget::keyPressEvent( event );
                                break;

                        }
                }
                else
                {
                        QWidget::keyPressEvent( event );
                }
        }


        ///
        /// Key Release Event Handler
        ///
        void
        LabelEditor::keyReleaseEvent( QKeyEvent* event )
        {
                if ( event->key() == Qt::Key_Alt &&
                     ( mState == ArrowMove || mState == ArrowResize || mState == CreateDrag ) )
                {
                        if ( mState == ArrowMove )
                        {
                                applyMoveMotion( mLastRawWorldX, mLastRawWorldY, false );
                        }
                        else if ( mState == ArrowResize )
                        {
                                handleResizeMotion( mLastRawWorldX, mLastRawWorldY, false );
                        }
                        else if ( mState == CreateDrag )
                        {
                                applyCreateDragMotion( mLastRawWorldX, mLastRawWorldY, false );
                        }
                        event->accept();
                        return;
                }
                QWidget::keyReleaseEvent( event );
        }


        ///
        /// Paint Event Handler
        ///
        void
        LabelEditor::paintEvent( QPaintEvent* event )
        {
                if ( mModel )
                {
                        QPainter painter( this );

                        painter.setRenderHint( QPainter::Antialiasing, true );
                        painter.setRenderHint( QPainter::TextAntialiasing, true );
                        painter.setRenderHint( QPainter::SmoothPixmapTransform, true );

                        /* Fill background before any transformations using theme work backdrop */
                        painter.setBrush( QBrush( theme::Theme::instance().palette().work ) );
                        painter.setPen( Qt::NoPen );
                        painter.drawRect( rect() );

                        /* Transform to label coordinates. */
                        painter.save();
                        painter.scale( mScale, mScale );
                        painter.translate( mX0.pt(), mY0.pt() );

                        /* Now draw from the bottom layer up. */
                        drawBgLayer( &painter );
                        drawGridLayer( &painter );
                        drawMarkupLayer( &painter );
                        drawObjectsLayer( &painter );
                        drawFgLayer( &painter );
                        drawHighlightLayer( &painter );
                        drawDropTargetLayer( &painter );
                        drawSelectRegionLayer( &painter );
                        drawSnapGuidesLayer( &painter );

                        painter.restore();

                        /* Screen-space overlays (snap cursor caption). */
                        drawSnapCaption( &painter );

                        /* Editor-only overlays: unmapped-field warnings and the drop caption. */
                        drawUnmappedFieldsOverlay( &painter );
                        drawInvalidBarcodesOverlay( &painter );
                        drawDropCaption( &painter );
                }
        }


        //
        // Handle drag enter event
        //
        void LabelEditor::dragEnterEvent( QDragEnterEvent *event )
        {
                QString field;
                if ( fieldFromMime( event->mimeData(), field ) )
                {
                        mDropField = field;
                        mDropPos   = event->position();
                        mDropPlacement = DropPlacement::Replace;
                        update();
                        event->acceptProposedAction();
                }
                else if ( event->mimeData()->hasUrls()   ||
                     event->mimeData()->hasImage()  ||
                     event->mimeData()->hasText() )
                {
                        event->acceptProposedAction();
                }
                else
                {
                        event->ignore();
                }
        }


        //
        // Handle drag move event
        //
        void LabelEditor::dragMoveEvent( QDragMoveEvent *event )
        {
                // A data column or field being dragged: show which object the drop would bind.
                QString field;
                if ( fieldFromMime( event->mimeData(), field ) )
                {
                        QTransform transform;
                        transform.scale( mScale, mScale );
                        transform.translate( mX0.pt(), mY0.pt() );
                        const QPointF pWorld = transform.inverted().map( event->position() );
                        const model::Distance xDrop = model::Distance::pt( pWorld.x() );
                        const model::Distance yDrop = model::Distance::pt( pWorld.y() );
                        mDropTarget = dropTargetAt( xDrop, yDrop );
                        mDropPlacement = dropPlacementFor( mDropTarget, xDrop, yDrop,
                                                           ( event->modifiers() & Qt::ShiftModifier ) != 0 );
                        mDropField = field;
                        mDropPos   = event->position();
                        update();
                        event->acceptProposedAction();
                        return;
                }

                if ( event->mimeData()->hasUrls()   ||
                     event->mimeData()->hasImage()  ||
                     event->mimeData()->hasText() )
                {
                        event->acceptProposedAction();
                }
                else
                {
                        event->ignore();
                }
        }


        //
        // Handle drop event
        //
        void LabelEditor::dropEvent( QDropEvent *event )
        {
                /*
                 * Transform to label coordinates
                 */
                QTransform transform;

                transform.scale( mScale, mScale );
                transform.translate( mX0.pt(), mY0.pt() );

                QPointF pWorld = transform.inverted().map( event->position() );
                auto xWorld = model::Distance::pt( pWorld.x() );
                auto yWorld = model::Distance::pt( pWorld.y() );
                auto p = model::Point( xWorld, yWorld );

                // A data column (or a ${field} chip): bind the object under the pointer, or
                // place a new text object when the drop lands on empty label.
                QString field;
                if ( fieldFromMime( event->mimeData(), field ) )
                {
                        model::ModelObject* target = dropTargetAt( xWorld, yWorld );
                        const DropPlacement placement = dropPlacementFor( target, xWorld, yWorld,
                                                                          ( event->modifiers() & Qt::ShiftModifier ) != 0 );
                        const QString rebind = rebindOldFieldFor( field, target );
                        mDropTarget = nullptr;
                        mDropField.clear();
                        mDropPlacement = DropPlacement::Replace;
                        const QString undoText = !rebind.isEmpty() ? tr( "Rebind field" )
                                                 : ( target ? tr( "Bind field" ) : tr( "Add field" ) );
                        mUndoRedoModel->checkpoint( undoText );
                        bindFieldAt( field, p, target, placement );
                        emit fieldDropped();
                        event->acceptProposedAction();
                        update();
                        return;
                }

                if ( event->mimeData()->hasUrls() )
                {
                        mUndoRedoModel->checkpoint( tr("Drop") );
                        mModel->pasteAsUrls( event->mimeData(), p );
                        event->acceptProposedAction();
                }
                else if ( event->mimeData()->hasImage() )
                {
                        mUndoRedoModel->checkpoint( tr("Drop") );
                        mModel->pasteAsImage( event->mimeData(), p );
                        event->acceptProposedAction();
                }
                else if ( event->mimeData()->hasText() )
                {
                        mUndoRedoModel->checkpoint( tr("Drop") );
                        mModel->pasteAsText( event->mimeData(), p );
                        event->acceptProposedAction();
                }
                else
                {
                        event->ignore();
                }
        }


        //
        // Handle drag leave event
        //
        void LabelEditor::dragLeaveEvent( QDragLeaveEvent *event )
        {
                if ( mDropTarget || !mDropField.isEmpty() )
                {
                        mDropTarget = nullptr;
                        mDropField.clear();
                        update();
                }
                QWidget::dragLeaveEvent( event );
        }


        ///
        /// The topmost bindable object (text, barcode, or image) whose box contains the point.
        /// Shapes and lines cannot hold a field, so dragging over a decorative border box still
        /// drops onto the label as a new text object.
        ///
        model::ModelObject* LabelEditor::dropTargetAt( model::Distance x, model::Distance y ) const
        {
                const auto& objects = mModel->objectList();
                for ( int i = static_cast<int>( objects.size() ) - 1; i >= 0; --i )
                {
                        model::ModelObject* object = objects.at( i );
                        if ( !dynamic_cast<model::ModelTextObject*>( object ) &&
                             !dynamic_cast<model::ModelBarcodeObject*>( object ) &&
                             !dynamic_cast<model::ModelImageObject*>( object ) )
                        {
                                continue;
                        }

                        bool invertible = false;
                        const QTransform inv = object->matrix().inverted( &invertible );
                        if ( !invertible )
                        {
                                continue;
                        }
                        const QPointF local = inv.map( QPointF( x.pt() - object->x0().pt(), y.pt() - object->y0().pt() ) );
                        if ( QRectF( 0, 0, object->w().pt(), object->h().pt() ).contains( local ) )
                        {
                                return object;
                        }
                }
                return nullptr;
        }


        ///
        /// How a drop of "field" lands on "object": replace its text, or — only when Shift is
        /// held — insert after/before depending on which half of the (rotated) box the pointer is in.
        ///
        LabelEditor::DropPlacement LabelEditor::dropPlacementFor( const model::ModelObject* object,
                                                                   model::Distance x,
                                                                   model::Distance y,
                                                                   bool            shift )
        {
                if ( !shift )
                {
                        return DropPlacement::Replace;
                }
                if ( !dynamic_cast<const model::ModelTextObject*>( object ) )
                {
                        return DropPlacement::Replace;
                }

                bool invertible = false;
                const QTransform inv = object->matrix().inverted( &invertible );
                if ( !invertible )
                {
                        return DropPlacement::Replace;
                }
                const QPointF local = inv.map( QPointF( x.pt() - object->x0().pt(),
                                                         y.pt() - object->y0().pt() ) );
                return ( local.x() >= object->w().pt() / 2.0 ) ? DropPlacement::After
                                                               : DropPlacement::Before;
        }


        ///
        /// Is this drag a data column, or a ${field} chip?  If so, which field.
        ///
        bool LabelEditor::fieldFromMime( const QMimeData* mime, QString& field )
        {
                const QString type = ribbon::ContentPanel::columnMimeType();
                if ( mime->hasFormat( type ) )
                {
                        field = QString::fromUtf8( mime->data( type ) ).trimmed();
                        return !field.isEmpty();
                }

                if ( mime->hasText() && !mime->hasUrls() && !mime->hasImage() )
                {
                        static const QRegularExpression re( QStringLiteral( R"(^\$\{([^}:]+)\}$)" ) );
                        const auto m = re.match( mime->text().trimmed() );
                        if ( m.hasMatch() )
                        {
                                field = m.captured( 1 ).trimmed();
                                return !field.isEmpty();
                        }
                }
                return false;
        }


        ///
        /// Put a field on the label: into the object it was dropped on, or as a new text object.
        ///
        void LabelEditor::bindFieldAt( const QString& field, model::Point p, model::ModelObject* object,
                                       DropPlacement placement )
        {
                const QString token = QStringLiteral( "${%1}" ).arg( field );

                if ( auto* text = dynamic_cast<model::ModelTextObject*>( object ) )
                {
                        const QString rebind = ( placement == DropPlacement::Replace )
                                ? rebindOldFieldFor( field, object ) : QString();
                        if ( !rebind.isEmpty() )
                        {
                                // The object holds nothing but an unmapped ${old} token: point that
                                // field at the dropped column instead of appending a second token,
                                // the same mapping the panel's "Needs a column" choice records.
                                model::ExternalDataSource src = mModel->externalDataSource();
                                src.columnMap.insert( rebind, field );
                                mModel->setExternalDataSource( src );
                        }
                        else
                        {
                                switch ( placement )
                                {
                                case DropPlacement::After:
                                {
                                        QString t = text->text();
                                        if ( !t.isEmpty() && !t.endsWith( QLatin1Char( ' ' ) ) &&
                                             !t.endsWith( QLatin1Char( '\n' ) ) )
                                        {
                                                t += QLatin1Char( ' ' );
                                        }
                                        text->setText( t + token );
                                        break;
                                }
                                case DropPlacement::Before:
                                        text->setText( token + QLatin1Char( ' ' ) + text->text() );
                                        break;
                                case DropPlacement::Replace:
                                default:
                                        text->setText( token );
                                        break;
                                }
                        }
                }
                else if ( auto* barcode = dynamic_cast<model::ModelBarcodeObject*>( object ) )
                {
                        barcode->setBcData( token );
                }
                else if ( auto* image = dynamic_cast<model::ModelImageObject*>( object ) )
                {
                        image->setFilenameNode( model::TextNode( true, field ) );
                }
                else
                {
                        auto* newText = new model::ModelTextObject();
                        newText->setText( token );
                        newText->setSize( newText->naturalSize() );
                        newText->setPosition( p.x(), p.y() );
                        mModel->addObject( newText );
                        object = newText;
                }

                mModel->unselectAll();
                mModel->selectObject( object );
        }


        ///
        /// Outline the object a dragged column would be bound to.
        ///
        void LabelEditor::drawDropTargetLayer( QPainter* painter )
        {
                if ( !mDropTarget || !mModel->objectList().contains( mDropTarget ) )
                {
                        return;
                }

                const auto& pal = theme::Theme::instance().palette();

                painter->save();
                painter->translate( mDropTarget->x0().pt(), mDropTarget->y0().pt() );
                painter->setTransform( mDropTarget->matrix(), true );

                QColor fill = pal.accent;
                fill.setAlpha( 40 );
                QPen pen( pal.accent, 2.5 );
                pen.setCosmetic( true );
                painter->setPen( pen );
                painter->setBrush( fill );
                painter->drawRect( QRectF( 0, 0, mDropTarget->w().pt(), mDropTarget->h().pt() ) );

                painter->restore();
        }


        ///
        /// When the object is a text that holds nothing but a lone ${old} token that no column
        /// fills, and "field" is a real source column with another name: the field to rebind.
        ///
        QString LabelEditor::rebindOldFieldFor( const QString& field, model::ModelObject* object ) const
        {
                auto* text = dynamic_cast<model::ModelTextObject*>( object );
                if ( !text || !mModel || !mModel->externalDataSource().isValid() )
                {
                        return QString();
                }

                const QString oldField = singleTokenField( text->text() );
                if ( oldField.isEmpty() || field == oldField )
                {
                        return QString();
                }
                if ( !mModel->sourceColumns().contains( field ) )
                {
                        return QString();
                }

                for ( const auto& b : model::FieldBindings::compute( *mModel, mModel->sourceColumns() ) )
                {
                        if ( b.field == oldField )
                        {
                                return b.needsColumn() ? oldField : QString();
                        }
                }
                return QString();
        }


        ///
        /// What dropping the dragged column would do to this object, as a caption.
        ///
        QString LabelEditor::dropCaptionText( const QString& field, const model::ModelObject* object,
                                              DropPlacement placement )
        {
                if ( dynamic_cast<const model::ModelTextObject*>( object ) )
                {
                        switch ( placement )
                        {
                        case DropPlacement::After:
                                return tr( "Add “%1” after the text" ).arg( field );
                        case DropPlacement::Before:
                                return tr( "Add “%1” before the text" ).arg( field );
                        case DropPlacement::Replace:
                        default:
                                return tr( "Replace text with “%1”" ).arg( field );
                        }
                }
                if ( dynamic_cast<const model::ModelBarcodeObject*>( object ) )
                {
                        return tr( "Bind barcode to “%1”" ).arg( field );
                }
                if ( dynamic_cast<const model::ModelImageObject*>( object ) )
                {
                        return tr( "Use “%1” as image file" ).arg( field );
                }
                return tr( "Add “%1”" ).arg( field );
        }


        ///
        /// Caption for the column being dragged over the label right now, rebind included.
        ///
        QString LabelEditor::dropCaptionTextFor( const QString& field, model::ModelObject* object,
                                                  DropPlacement placement ) const
        {
                const QString rebind = rebindOldFieldFor( field, object );
                if ( !rebind.isEmpty() )
                {
                        return tr( "Rebind “%1” to “%2”" )
                                       .arg( QStringLiteral( "${%1}" ).arg( rebind ), field );
                }
                return dropCaptionText( field, object, placement );
        }


        ///
        /// Caption pill near the pointer while a column is dragged over the label
        /// (in widget/screen pixel coordinates).
        ///
        void LabelEditor::drawDropCaption( QPainter* painter )
        {
                if ( mDropField.isEmpty() )
                {
                        return;
                }

                model::ModelObject* target = nullptr;
                if ( mDropTarget && mModel->objectList().contains( mDropTarget ) )
                {
                        target = mDropTarget;
                }
                drawCaption( painter, mDropPos, { dropCaptionTextFor( mDropField, target, mDropPlacement ) } );
        }


        ///
        /// While Show row data is on, an object whose ${field} has no column resolves to
        /// empty and is invisible: outline such objects and say which field is missing
        /// (in widget/screen pixel coordinates; editor-only, never printed).
        ///
        void LabelEditor::drawUnmappedFieldsOverlay( QPainter* painter )
        {
                if ( !mModel || !mShowRowData )
                {
                        return;
                }

                const QList<model::FieldBinding> bindings =
                        model::FieldBindings::compute( *mModel, mModel->sourceColumns() );

                QSet<QString> needingNames;
                for ( const auto& b : model::FieldBindings::needingColumn( bindings ) )
                {
                        needingNames.insert( b.field );
                }
                if ( needingNames.isEmpty() )
                {
                        return;
                }

                const QColor warn = theme::Theme::instance().palette().warn;

                for ( model::ModelObject* object : mModel->objectList() )
                {
                        QStringList fields;
                        for ( const QString& name : objectFieldNames( object ) )
                        {
                                if ( needingNames.contains( name ) )
                                {
                                        fields.append( name );
                                }
                        }
                        if ( fields.isEmpty() )
                        {
                                continue;
                        }
                        fields.sort();

                        QTransform t;
                        t.scale( mScale, mScale );
                        t.translate( mX0.pt(), mY0.pt() );
                        t.translate( object->x0().pt(), object->y0().pt() );
                        t = t * object->matrix();

                        const double w = object->w().pt();
                        const double h = object->h().pt();
                        const QPolygonF box = t.map( QPolygonF( QRectF( 0, 0, w, h ) ) );

                        painter->save();
                        QPen pen( warn, 2.0, Qt::DashLine );
                        pen.setCosmetic( true );
                        painter->setPen( pen );
                        painter->setBrush( Qt::NoBrush );
                        painter->drawPolygon( box );
                        painter->restore();

                        QStringList lines;
                        for ( const QString& field : fields )
                        {
                                lines.append( tr( "${%1} · no column" ).arg( field ) );
                        }
                        const QRectF bounds = box.boundingRect();
                        drawCaption( painter, box.first(), lines, &bounds );
                }
        }


        ///
        /// With "Show row data": outline a barcode whose data does not make a valid barcode for the
        /// row on show (it would print blank).
        ///
        void LabelEditor::drawInvalidBarcodesOverlay( QPainter* painter )
        {
                if ( !mModel || !mShowRowData || mModel->fillRows().isEmpty() )
                {
                        return;
                }

                const auto& rows = mModel->fillRows();
                const auto& row = rows.at( qBound( 0, mPreviewRow, static_cast<int>( rows.size() ) - 1 ) );
                merge::Record record;
                for ( auto it = row.constBegin(); it != row.constEnd(); ++it )
                {
                        record[ it.key() ] = it.value();
                }
                record.setSelected( true );

                const QColor warn = theme::Theme::instance().palette().warn;

                // A barcode that already carries the "no column" caption does not need a second one
                QSet<QString> needingNames;
                for ( const auto& b : model::FieldBindings::needingColumn(
                              model::FieldBindings::compute( *mModel, mModel->sourceColumns() ) ) )
                {
                        needingNames.insert( b.field );
                }

                for ( model::ModelObject* object : mModel->objectList() )
                {
                        auto* barcode = dynamic_cast<model::ModelBarcodeObject*>( object );
                        if ( !barcode || barcode->isDataValidFor( record, mModel->variables() ) )
                        {
                                continue;
                        }
                        bool alreadyFlagged = false;
                        for ( const QString& name : objectFieldNames( object ) )
                        {
                                alreadyFlagged = alreadyFlagged || needingNames.contains( name );
                        }
                        if ( alreadyFlagged )
                        {
                                continue;
                        }

                        QTransform t;
                        t.scale( mScale, mScale );
                        t.translate( mX0.pt(), mY0.pt() );
                        t.translate( object->x0().pt(), object->y0().pt() );
                        t = t * object->matrix();
                        const QPolygonF box = t.map( QPolygonF( QRectF( 0, 0, object->w().pt(), object->h().pt() ) ) );

                        painter->save();
                        QPen pen( warn, 2.0, Qt::DashLine );
                        pen.setCosmetic( true );
                        painter->setPen( pen );
                        painter->setBrush( Qt::NoBrush );
                        painter->drawPolygon( box );
                        painter->restore();

                        const QRectF bounds = box.boundingRect();
                        drawCaption( painter, box.first(), { tr( "Barcode data is not valid for this row" ) }, &bounds );
                }
        }


        ///
        /// Show the values of a Fill row on the label
        ///
        void LabelEditor::setShowRowData( bool on )
        {
                if ( on != mShowRowData )
                {
                        mShowRowData = on;
                        update();
                }
        }


        void LabelEditor::setPreviewRow( int row )
        {
                if ( row != mPreviewRow )
                {
                        mPreviewRow = row;
                        update();
                }
        }


        ///
        /// Draw Background Layer
        ///
        void
        LabelEditor::drawBgLayer( QPainter* painter )
        {
                /*
                 * Draw shadow
                 */
                painter->save();

                painter->setBrush( QBrush( shadowColor ) );
                painter->setPen( Qt::NoPen );

                painter->translate( shadowOffsetPixels/mScale, shadowOffsetPixels/mScale );

                if ( mModel->rotate() )
                {
                        painter->rotate( -90 );
                        painter->translate( -mModel->frame()->w().pt(), 0 );
                }
                painter->drawPath( mModel->frame()->path() );

                painter->restore();


                /*
                 * Draw label
                 */
                painter->save();

                painter->setBrush( QBrush( labelColor ) );
                painter->setPen( Qt::NoPen );

                if ( mModel->rotate() )
                {
                        painter->rotate( -90 );
                        painter->translate( -mModel->frame()->w().pt(), 0 );
                }
                painter->drawPath( mModel->frame()->path() );

                painter->restore();
        }


        ///
        /// Draw Grid Layer
        ///
        void
        LabelEditor::drawGridLayer( QPainter* painter )
        {
                if ( mGridVisible )
                {
                        auto gridSpacing = model::Settings::gridSpacing();
                        auto gridOrigin  = model::Settings::gridOrigin();

                        bool isRectangular = dynamic_cast<const model::FrameRect*>( mModel->frame() );

                        model::Distance w = mModel->frame()->w();
                        model::Distance h = mModel->frame()->h();

                        // Set origin of grid.  For non-rectangular labels (e.g. round, cd, etc.),
                        // ignore the gridOrigin setting and always use the center of the label.
                        auto x0 = gridSpacing;
                        auto y0 = gridSpacing;
                        if ( gridOrigin == model::Settings::ORIGIN_CENTER || !isRectangular )
                        {
                                x0 = fmod( w/2, gridSpacing );
                                y0 = fmod( h/2, gridSpacing );
                        }

                        painter->save();
                        if ( mModel->rotate() )
                        {
                                painter->rotate( -90 );
                                painter->translate( -mModel->frame()->w().pt(), 0 );
                        }

                        painter->setClipPath( mModel->frame()->path() );

                        QColor themedGrid = theme::Theme::instance().palette().line2;
                        // Paper is always white; soften darker dark-mode line2 so the grid stays subtle
                        themedGrid.setAlpha( themedGrid.lightness() < 128 ? 56 : 160 );
                        QPen pen( themedGrid, gridLineWidthPixels );
                        pen.setCosmetic( true );
                        painter->setPen( pen );

                        for ( model::Distance x = x0; x < w; x += gridSpacing )
                        {
                                painter->drawLine( x.pt(), 0, x.pt(), h.pt() );
                        }

                        for ( model::Distance y = y0; y < h; y += gridSpacing )
                        {
                                painter->drawLine( 0, y.pt(), w.pt(), y.pt() );
                        }

                        painter->restore();
                }
        }


        ///
        /// Draw Markup Layer
        ///
        void
        LabelEditor::drawMarkupLayer( QPainter* painter )
        {
                if ( mMarkupVisible )
                {
                        painter->save();

                        const bool tintSafeArea = mActiveSnap.hasSafeAreaSnap();
                        const QColor accentColor = theme::Theme::instance().palette().accent;

                        painter->setBrush( Qt::NoBrush );

                        if ( mModel->rotate() )
                        {
                                painter->rotate( -90 );
                                painter->translate( -mModel->frame()->w().pt(), 0 );
                        }

                        for( auto& markup : mModel->frame()->markups() )
                        {
                                const bool isMargin = ( dynamic_cast<const model::MarkupMargin*>( markup.get() ) != nullptr );
                                QPen pen( (tintSafeArea && isMargin) ? accentColor : markupLineColor,
                                          markupLineWidthPixels );
                                pen.setCosmetic( true );
                                painter->setPen( pen );
                                painter->drawPath( markup->path( *mModel->frame() ) );
                        }

                        painter->restore();
                }
        }


        ///
        /// Draw Objects Layer
        ///
        void
        LabelEditor::drawObjectsLayer( QPainter* painter )
        {
                // "Show row data": draw the label as it prints for one Fill row, not as ${field} placeholders.
                const auto& rows = mModel->fillRows();
                if ( mShowRowData && !rows.isEmpty() )
                {
                        const auto& row = rows.at( qBound( 0, mPreviewRow, static_cast<int>( rows.size() ) - 1 ) );
                        merge::Record record;
                        for ( auto it = row.constBegin(); it != row.constEnd(); ++it )
                        {
                                record[ it.key() ] = it.value();
                        }
                        record.setSelected( true );
                        mModel->draw( painter, false, record, mModel->variables() );
                        return;
                }

                mModel->draw( painter, true, merge::NullRecord(), model::Variables() );
        }


        ///
        /// Draw Foreground Layer
        ///
        void
        LabelEditor::drawFgLayer( QPainter* painter )
        {
                /*
                 * Draw label outline
                 */
                painter->save();

                QPen pen( theme::Theme::instance().palette().line2, labelOutlineWidthPixels );
                pen.setCosmetic( true );
                painter->setBrush( QBrush( Qt::NoBrush ) );
                painter->setPen( pen );

                if ( mModel->rotate() )
                {
                        painter->rotate( -90 );
                        painter->translate( -mModel->frame()->w().pt(), 0 );
                }
                painter->drawPath( mModel->frame()->path() );

                painter->restore();
        }


        ///
        /// Draw Highlight Layer
        ///
        void
        LabelEditor::drawHighlightLayer( QPainter* painter )
        {
                painter->save();

                const auto& pal = theme::Theme::instance().palette();
                const double s = 1.0 / mScale;
                const double hs = 7.0 * s;

                for ( model::ModelObject* object : mModel->objectList() )
                {
                        if ( !object->isSelected() )
                        {
                                continue;
                        }

                        painter->save();
                        painter->translate( object->x0().pt(), object->y0().pt() );
                        painter->setTransform( object->matrix(), true );

                        const double w = object->w().pt();
                        const double h = object->h().pt();
                        const bool isLine = ( dynamic_cast<model::ModelLineObject*>( object ) != nullptr );

                        // Dashed accent selection box (SPEC 8)
                        QPen outlinePen( pal.accent, 1.5, Qt::DashLine );
                        outlinePen.setCosmetic( true );
                        painter->setPen( outlinePen );
                        painter->setBrush( Qt::NoBrush );
                        if ( isLine )
                        {
                                painter->drawLine( QPointF( 0, 0 ), QPointF( w, h ) );
                        }
                        else
                        {
                                painter->drawRect( QRectF( 0, 0, w, h ) );
                        }

                        // Accent-stroked white square resize handles (hit testing stays in ModelObject)
                        QPen handlePen( pal.accent, 1.5 );
                        handlePen.setCosmetic( true );
                        painter->setPen( handlePen );
                        painter->setBrush( QColor( Qt::white ) );

                        auto drawHandle = [&]( double hx, double hy )
                        {
                                painter->drawRect( QRectF( hx - hs / 2.0, hy - hs / 2.0, hs, hs ) );
                        };

                        if ( isLine )
                        {
                                drawHandle( 0, 0 );
                                drawHandle( w, h );
                        }
                        else
                        {
                                drawHandle( 0,     0 );
                                drawHandle( w / 2, 0 );
                                drawHandle( w,     0 );
                                drawHandle( w,     h / 2 );
                                drawHandle( w,     h );
                                drawHandle( w / 2, h );
                                drawHandle( 0,     h );
                                drawHandle( 0,     h / 2 );
                        }

                        painter->restore();
                }

                painter->restore();
        }


        ///
        /// Draw Select Region Layer
        ///
        void
        LabelEditor::drawSelectRegionLayer( QPainter* painter )
        {
                if ( mSelectRegionVisible )
                {
                        painter->save();

                        const QColor accent = theme::Theme::instance().palette().accent;
                        QColor fill = accent;
                        fill.setAlpha( 38 );
                        QPen pen( accent, 1.5 );
                        pen.setCosmetic( true );
                        painter->setBrush( fill );
                        painter->setPen( pen );

                        painter->drawRect( mSelectRegion.rect() );

                        painter->restore();
                }

        }


        ///
        /// Draw Active Snap Guides Layer (in label coordinates)
        ///
        void
        LabelEditor::drawSnapGuidesLayer( QPainter* painter )
        {
                if ( mActiveSnap.guides.isEmpty() || !mModel )
                {
                        return;
                }

                painter->save();

                if ( mModel->frame() )
                {
                        QPainterPath clipPath = mModel->frame()->path();
                        if ( mModel->rotate() )
                        {
                                QTransform rot;
                                rot.rotate( -90 );
                                rot.translate( -mModel->frame()->w().pt(), 0 );
                                clipPath = rot.map( clipPath );
                        }
                        painter->setClipPath( clipPath );
                }

                const QColor accent = theme::Theme::instance().palette().accent;
                const double labelW = mModel->w().pt();
                const double labelH = mModel->h().pt();

                for ( const SnapGuide& guide : mActiveSnap.guides )
                {
                        QPen pen( accent, 1.0 );
                        pen.setCosmetic( true );
                        if ( guide.kind == SnapGuideKind::Center )
                        {
                                pen.setStyle( Qt::CustomDashLine );
                                pen.setDashPattern( { 4.0, 3.0 } );
                        }
                        else
                        {
                                pen.setStyle( Qt::SolidLine );
                        }
                        painter->setPen( pen );

                        if ( guide.orientation == SnapGuideOrientation::Vertical )
                        {
                                painter->drawLine( QPointF( guide.position, 0.0 ),
                                                   QPointF( guide.position, labelH ) );
                        }
                        else
                        {
                                painter->drawLine( QPointF( 0.0, guide.position ),
                                                   QPointF( labelW, guide.position ) );
                        }
                }

                painter->restore();
        }


        ///
        /// Draw Snap Caption Near Cursor (in widget/screen pixel coordinates)
        ///
        void
        LabelEditor::drawSnapCaption( QPainter* painter )
        {
                if ( mActiveSnap.guides.isEmpty() )
                {
                        return;
                }

                QStringList lines;
                lines.reserve( mActiveSnap.guides.size() );
                for ( const SnapGuide& guide : mActiveSnap.guides )
                {
                        if ( !guide.description.isEmpty() )
                        {
                                lines.push_back( guide.description );
                        }
                }
                if ( lines.isEmpty() )
                {
                        return;
                }

                drawCaption( painter, mLastCursorWidgetPos, lines );
        }


        ///
        /// Draw a small caption pill near a point (in widget/screen pixel coordinates)
        ///
        void
        LabelEditor::drawCaption( QPainter* painter, const QPointF& anchor, const QStringList& lines, const QRectF* avoid )
        {
                if ( lines.isEmpty() )
                {
                        return;
                }

                painter->save();

                const auto& pal = theme::Theme::instance().palette();
                QFont font = theme::Theme::instance().uiFont();
                font.setPixelSize( 12 );
                painter->setFont( font );

                const QFontMetricsF fm( font );
                double maxTextW = 0.0;
                for ( const QString& line : lines )
                {
                        maxTextW = std::max( maxTextW, fm.horizontalAdvance( line ) );
                }
                const double lineH = fm.height();
                const double lineGap = 2.0;
                const double pad = 6.0;
                const double radius = 6.0;
                const double textH = lines.size() * lineH + std::max( 0, int( lines.size() ) - 1 ) * lineGap;
                const double boxW = std::ceil( maxTextW ) + 2.0 * pad;
                const double boxH = std::ceil( textH ) + 2.0 * pad;

                double x = anchor.x() + 14.0;
                double y = anchor.y() + 14.0;
                const double margin = 4.0;
                if ( x + boxW > width() - margin )
                {
                        x = std::max( margin, anchor.x() - 14.0 - boxW );
                }
                if ( y + boxH > height() - margin )
                {
                        y = std::max( margin, anchor.y() - 14.0 - boxH );
                }

                if ( avoid )
                {
                        // A warning about an object sits just above it (below when there is no room), so it
                        // never covers the text it is about
                        x = std::max( margin, std::min( avoid->left(), width() - margin - boxW ) );
                        y = avoid->top() - boxH - 4.0;
                        if ( y < margin )
                        {
                                y = avoid->bottom() + 4.0;
                        }
                }

                const QRectF boxRect( x, y, boxW, boxH );
                painter->setBrush( pal.panel );
                painter->setPen( QPen( avoid ? pal.warn : pal.line2, 1.0 ) );
                painter->drawRoundedRect( boxRect, radius, radius );

                painter->setPen( pal.ink );
                double ty = y + pad;
                for ( const QString& line : lines )
                {
                        painter->drawText( QRectF( x + pad, ty, maxTextW + 2.0, lineH ),
                                           Qt::AlignLeft | Qt::AlignVCenter,
                                           line );
                        ty += lineH + lineGap;
                }

                painter->restore();
        }


        ///
        /// Settings changed handler
        ///
        void LabelEditor::onSettingsChanged()
        {
                model::Units units = model::Settings::units();

                mStepSize = model::Distance( units.resolution(), units );

                update();
        }


        ///
        /// Model size changed handler
        ///
        void LabelEditor::onModelSizeChanged()
        {
                if (mZoomToFitFlag)
                {
                        double wPixels = mScrollArea->maximumViewportSize().width();
                        double hPixels = mScrollArea->maximumViewportSize().height();

                        double x_scale = ( wPixels - ZOOM_TO_FIT_PAD ) / mModel->w().pt();
                        double y_scale = ( hPixels - ZOOM_TO_FIT_PAD ) / mModel->h().pt();
                        double newZoom = qMin( x_scale, y_scale ) * model::PTS_PER_INCH / physicalDpiX();

                        // Limits
                        newZoom = qMin( newZoom, zoomLevels[0] );
                        newZoom = qMax( newZoom, zoomLevels[nZoomLevels-1] );

                        mZoom = newZoom;
                }

                /* Actual scale depends on DPI of display (assume DpiX == DpiY). */
                mScale = mZoom * physicalDpiX() / model::PTS_PER_INCH;

                setMinimumSize( mScale*mModel->w().pt() + ZOOM_TO_FIT_PAD,
                                mScale*mModel->h().pt() + ZOOM_TO_FIT_PAD );

                /* Adjust origin to center label in widget. */
                mX0 = (width()/mScale - mModel->w()) / 2;
                mY0 = (height()/mScale - mModel->h()) / 2;

                update();

                emit zoomChanged();
        }


} // namespace glabels
