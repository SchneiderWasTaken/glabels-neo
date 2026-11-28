//  LabelEditor.hpp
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

#ifndef LabelEditor_hpp
#define LabelEditor_hpp


#include "SnapEngine.hpp"
#include "model/Handle.hpp"
#include "model/Model.hpp"
#include "model/ModelObject.hpp"
#include "model/Region.hpp"

#include <QPainter>
#include <QPointF>
#include <QRectF>
#include <QScrollArea>
#include <QStringList>
#include <QWidget>


namespace glabels
{

        // Forward References
        class UndoRedoModel;


        ///
        /// LabelEditor Widget
        ///
        class LabelEditor : public QWidget
        {
                Q_OBJECT

                /////////////////////////////////////
                // Lifecycle
                /////////////////////////////////////
        public:
                LabelEditor( QScrollArea* scrollArea, QWidget* parent = nullptr );


                /////////////////////////////////////
                // Signals
                /////////////////////////////////////
        signals:
                void contextMenuActivate( model::Point p );
                void zoomChanged();
                void pointerMoved( model::Point p );
                void pointerExited();
                void modeChanged();
                void fieldDropped();     // a data column was dropped on the label


                /////////////////////////////////////
                // Parameters
                /////////////////////////////////////
        public:
                double zoom() const;
                double scale() const;
                bool markupVisible() const;
                bool qridVisible() const;
                QPointF labelToWidget( const QPointF& labelPt ) const;
                const SnapResult& activeSnap() const;


                /////////////////////////////////////
                // Model
                /////////////////////////////////////
        public:
                void setModel( model::Model* model, UndoRedoModel* undoRedoModel );


                /////////////////////////////////////
                // Visibility operations
                /////////////////////////////////////
        public:
                void setGridVisible( bool visibleFlag );
                void setMarkupVisible( bool visibleFlag );

                /// Show the values of one Fill row on the label, instead of ${field} placeholders
                void setShowRowData( bool on );
                void setPreviewRow( int row );


                /////////////////////////////////////
                // Drop feedback
                /////////////////////////////////////
        public:
                /// How a drop lands on a text object: replace its text, or (only with Shift held)
                /// insert the dropped field before or after the existing text.
                enum class DropPlacement {
                        Replace,   ///< the field replaces the object's text (the default)
                        After,     ///< Shift + right half: append after the existing text
                        Before     ///< Shift + left half:  insert before the existing text
                };

                /// What dropping the dragged column would do to this object, as a caption
                static QString dropCaptionText( const QString& field, const model::ModelObject* object,
                                                 DropPlacement placement = DropPlacement::Replace );


                /////////////////////////////////////
                // Zoom operations
                /////////////////////////////////////
        public:
                void zoomIn();
                void zoomOut();
                void zoom1To1();
                void zoomToFit();
                bool isZoomMax() const;
                bool isZoomMin() const;
        private:
                void setZoomReal( double zoom, bool zoomToFitFlag );


                /////////////////////////////////////
                // Mode operations
                /////////////////////////////////////
        public:
                void arrowMode();
                void createBoxMode();
                void createEllipseMode();
                void createLineMode();
                void createImageMode();
                void createTextMode();
                void createBarcodeMode();


                /////////////////////////////////////
                // Event handlers
                /////////////////////////////////////
        protected:
                void resizeEvent( QResizeEvent* event ) override;
                void mousePressEvent( QMouseEvent* event ) override;
                void mouseMoveEvent( QMouseEvent* event ) override;
                void mouseReleaseEvent( QMouseEvent* event ) override;
                void leaveEvent( QEvent* event ) override;
                void keyPressEvent( QKeyEvent* event ) override;
                void keyReleaseEvent( QKeyEvent* event ) override;
                void paintEvent( QPaintEvent* event ) override;
                void dragEnterEvent( QDragEnterEvent *event ) override;
                void dragMoveEvent( QDragMoveEvent *event ) override;
                void dragLeaveEvent( QDragLeaveEvent *event ) override;
                void dropEvent( QDropEvent *event ) override;


                /////////////////////////////////////
                // Private methods
                /////////////////////////////////////
        private:
                static QRectF  objectSnapBounds( const model::ModelObject* object );
                static QString objectSnapTypeName( const model::ModelObject* object );
                SnapInset      safeAreaInset() const;
                static bool    fieldFromMime( const QMimeData* mime, QString& field );
                void           bindFieldAt( const QString& field, model::Point p, model::ModelObject* object,
                                            DropPlacement placement );
                void           drawDropTargetLayer( QPainter* painter );
                model::ModelObject* dropTargetAt( model::Distance x, model::Distance y ) const;
                static DropPlacement dropPlacementFor( const model::ModelObject* object,
                                                       model::Distance x, model::Distance y,
                                                       bool shift );

                /// When dropping "field" on "object" would rebind a lone unmapped ${old} token: its name
                QString        rebindOldFieldFor( const QString& field, model::ModelObject* object ) const;
                QString        dropCaptionTextFor( const QString& field, model::ModelObject* object,
                                                   DropPlacement placement ) const;
                void           drawDropCaption( QPainter* painter );
                void           drawUnmappedFieldsOverlay( QPainter* painter );
                void           drawInvalidBarcodesOverlay( QPainter* painter );
                SnapContext    buildSnapContext( bool excludeSelected,
                                                 const model::ModelObject* excludeObject = nullptr ) const;
                QRectF         selectionSnapBounds() const;
                void           clearActiveSnap();

                void applyMoveMotion( model::Distance xWorld,
                                      model::Distance yWorld,
                                      bool            bypassSnap );
                void handleResizeMotion( model::Distance xWorld,
                                         model::Distance yWorld,
                                         bool            bypassSnap );
                void applyCreateDragMotion( model::Distance xWorld,
                                            model::Distance yWorld,
                                            bool            bypassSnap );

                void drawBgLayer( QPainter* painter );
                void drawGridLayer( QPainter* painter );
                void drawMarkupLayer( QPainter* painter );
                void drawObjectsLayer( QPainter* painter );
                void drawFgLayer( QPainter* painter );
                void drawHighlightLayer( QPainter* painter );
                void drawSelectRegionLayer( QPainter* painter );
                void drawSnapGuidesLayer( QPainter* painter );
                void drawSnapCaption( QPainter* painter );
                void drawCaption( QPainter* painter, const QPointF& anchor, const QStringList& lines,
                                         const QRectF* avoid = nullptr );


                /////////////////////////////////////
                // Private slots
                /////////////////////////////////////
        private slots:
                void onSettingsChanged();
                void onModelSizeChanged();


                /////////////////////////////////////
                // Private data
                /////////////////////////////////////
        private:
                enum State {
                        IdleState,
                        ArrowSelectRegion,
                        ArrowMove,
                        ArrowResize,
                        CreateIdle,
                        CreateDrag
                };

                enum CreateType {
                        Box,
                        Ellipse,
                        Line,
                        Image,
                        Text,
                        Barcode
                };

                QScrollArea*         mScrollArea;

                model::Model*        mModel;
                UndoRedoModel*       mUndoRedoModel;

                double               mZoom;
                bool                 mZoomToFitFlag;
                double               mScale;
                model::Distance      mX0;
                model::Distance      mY0;

                bool                 mMarkupVisible;
                bool                 mShowRowData{ false };
                int                  mPreviewRow{ 0 };
                model::ModelObject*  mDropTarget{ nullptr };
                QString              mDropField;   ///< the column being dragged over the label, if any
                QPointF              mDropPos;     ///< where that column is being dragged
                DropPlacement        mDropPlacement{ DropPlacement::Replace };
                bool                 mGridVisible;

                double               mGridSpacing;
                model::Distance      mStepSize;

                State                mState;

                /* ArrowSelectRegion state */
                bool                 mSelectRegionVisible;
                model::Region        mSelectRegion;

                /* ArrowMove state */
                model::Distance      mMoveStartX;
                model::Distance      mMoveStartY;
                double               mMoveAppliedDx;
                double               mMoveAppliedDy;
                QRectF               mMoveStartBounds;

                /* ArrowResize state */
                model::ModelObject*     mResizeObject;
                model::Handle::Location mResizeHandleLocation;
                bool                    mResizeHonorAspect;

                /* CreateDrag state */
                CreateType           mCreateObjectType;
                model::ModelObject*  mCreateObject;
                model::Distance      mCreateX0;
                model::Distance      mCreateY0;

                /* Snap & guides state */
                SnapResult           mActiveSnap;
                QPointF              mLastCursorWidgetPos;
                model::Distance      mLastRawWorldX;
                model::Distance      mLastRawWorldY;


        };

}


#endif // LabelEditor_hpp
