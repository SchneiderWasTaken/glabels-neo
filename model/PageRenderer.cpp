//  PageRenderer.cpp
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


#include "PageRenderer.hpp"

#include "Model.hpp"

#include "merge/Merge.hpp"
#include "merge/None.hpp"
#include "merge/Record.hpp"

#include <QDebug>


//
// Private
//
namespace
{
        const QColor labelOutlineColor( 0, 0, 0 );
        const double labelOutlineWidth = 0.25;
        const double tickOffset = 2.25;
        const double tickLength = 18;
}


namespace glabels::model
{

        PageRenderer::PageRenderer( const Model* model )
        {
                if ( model )
                {
                        setModel( model );
                }
        }


        void PageRenderer::setModel( const Model* model )
        {
                mModel = model;

                connect( mModel, SIGNAL(changed()), this, SLOT(onModelChanged()) );

                onModelChanged();
        }


        const Model* PageRenderer::model() const
        {
                return mModel;
        }


        void PageRenderer::onModelChanged()
        {
                mMerge = mModel->merge();
                mOrigins = mModel->frame()->getOrigins();
                mNItemsPerPage = mModel->frame()->nLabels();
                mIsMerge = ( dynamic_cast<const merge::None*>(mMerge) == nullptr );
                updateNPages();

                emit changed();
        }


        void PageRenderer::setNCopies( int nCopies )
        {
                mNCopies = nCopies;
                updateNPages();

                emit changed();
        }


        void PageRenderer::setStartItem( int startItem )
        {
                mStartItem = startItem;
                updateNPages();

                emit changed();
        }


        void PageRenderer::setIsCollated( bool isCollated )
        {
                mIsCollated = isCollated;
                updateNPages();

                emit changed();
        }


        void PageRenderer::setAreGroupsContiguous( bool areGroupsContiguous )
        {
                mAreGroupsContiguous = areGroupsContiguous;
                updateNPages();

                emit changed();
        }


        void PageRenderer::setPrintOutlines( bool printOutlinesFlag )
        {
                mPrintOutlines = printOutlinesFlag;

                emit changed();
        }


        void PageRenderer::setPrintCropMarks( bool printCropMarksFlag )
        {
                mPrintCropMarks = printCropMarksFlag;

                emit changed();
        }


        void PageRenderer::setPrintReverse( bool printReverseFlag )
        {
                mPrintReverse = printReverseFlag;

                emit changed();
        }


        void PageRenderer::setIPage( int iPage )
        {
                mIPage = iPage;

                emit changed();
        }


        void PageRenderer::setVariableStartValues( const QMap<QString,QString>& startValues )
        {
                if ( startValues != mVariableStartValues )
                {
                        mVariableStartValues = startValues;

                        emit changed();
                }
        }


        const QMap<QString,QString>& PageRenderer::variableStartValues() const
        {
                return mVariableStartValues;
        }


        int PageRenderer::nItems() const
        {
                return mNItems;
        }


        int PageRenderer::nPages() const
        {
                return mNPages;
        }


        QRectF PageRenderer::pageRect() const
        {
                if ( mModel )
                {
                        return QRectF( 0, 0, mModel->tmplate().pageWidth().pt(), mModel->tmplate().pageHeight().pt() );
                }
                else
                {
                        return QRectF( 0, 0, 0, 0 );
                }
        }


        void PageRenderer::updateNPages()
        {
                if ( mModel )
                {
                        if ( !mIsMerge )
                        {
                                // Simple project
                                mLastItem = mStartItem + mNCopies - 1;
                                mNItems = mNCopies;
                                mNGroups = 1;
                                mNItemsPerGroup = mNItems;
                        }
                        else
                        {
                                // Merge project
                                if ( mIsCollated )
                                {
                                        // Collated Merge project
                                        mNItemsPerGroup = mMerge->nSelectedRecords();
                                        mNGroups = mNCopies;
                                }
                                else
                                {
                                        // Un-Collated Merge project
                                        mNItemsPerGroup = mNCopies;
                                        mNGroups = mMerge->nSelectedRecords();
                                }
                                if ( mAreGroupsContiguous )
                                {
                                        // Merge groups are contiguous
                                        mLastItem = mStartItem + mNGroups*mNItemsPerGroup - 1;
                                }
                                else
                                {
                                        // Merge groups start on new page
                                        mNPagesPerGroup = (mStartItem + mNItemsPerGroup - 1)/mNItemsPerPage + 1;
                                        mLastItem = (mNGroups-1)*mNPagesPerGroup*mNItemsPerPage + mStartItem + mNItemsPerGroup - 1;
                                }
                                mNItems = mNGroups*mNItemsPerGroup;
                        }
                }
                else
                {
                        mNPages = 0;
                }

                mNPages = mNItems ? mLastItem/mNItemsPerPage + 1 : 0;
        }


        ///
        /// Print
        ///
        void PageRenderer::print( QPrinter* printer ) const
        {
                // For thermal/roll printers (which report a "User defined" page
                // size from the driver), do NOT override the page size -- let
                // the driver use its configured stock.  Otherwise, set the page
                // size from the template as before.
                QRectF driverPaper = printer->paperRect( QPrinter::Point );
                if ( driverPaper.width() < 1 || driverPaper.height() < 1 )
                {
                        // Driver reports no paper size -- set it from the template.
                        QSizeF pageSize( mModel->tmplate().pageWidth().pt(), mModel->tmplate().pageHeight().pt() );
                        printer->setPageSize( QPageSize(pageSize, QPageSize::Point) );
                }

                printer->setFullPage( true );
                printer->setPageMargins( QMarginsF(0, 0, 0, 0), QPageLayout::Point );

                QPainter painter( printer );

                QRectF rectPx  = printer->paperRect( QPrinter::DevicePixel );
                QRectF rectPts = printer->paperRect( QPrinter::Point );
                painter.scale( rectPx.width()/rectPts.width(), rectPx.height()/rectPts.height() );


                for ( int iPage = 0; iPage < mNPages; iPage++ )
                {
                        if ( iPage )
                        {
                                printer->newPage();
                        }

                        printPage( &painter, iPage );
                }
        }


        ///
        /// Print page using persistent page number
        ///
        void PageRenderer::printPage( QPainter* painter ) const
        {
                printPage( painter, mIPage );
        }


        ///
        /// Print page
        ///
        void PageRenderer::printPage( QPainter* painter, int iPage ) const
        {
                if ( mModel )
                {
                        if ( !mIsMerge )
                        {
                                printSimplePage( painter, iPage );
                        }
                        else
                        {
                                if ( mIsCollated )
                                {
                                        printCollatedMergePage( painter, iPage );
                                }
                                else
                                {
                                        printUnCollatedMergePage( painter, iPage );
                                }
                        }
                }
        }


        void PageRenderer::printSimplePage( QPainter* painter, int iPage ) const
        {
                printCropMarks( painter );

                int iCopy = 0;
                int iItem = mStartItem;
                int iCurrentPage = 0;

                Variables variables( mModel->constVariables() );
                applyVariableStartValues( variables );

                while ( (iCopy < mNCopies) && (iCurrentPage <= iPage) )
                {
                        if ( iCurrentPage == iPage )
                        {
                                int i = iItem % mNItemsPerPage;

                                painter->save();

                                painter->translate( mOrigins[i].x().pt(), mOrigins[i].y().pt() );

                                painter->save();

                                clipLabel( painter );
                                printLabel( painter, merge::NullRecord(), variables );

                                painter->restore();  // From before clip

                                printOutline( painter );

                                painter->restore();  // From before translation
                        }

                        // Next copy
                        iCopy++;
                        iItem++;
                        iCurrentPage = iItem / mNItemsPerPage;

                        // User variable book keeping
                        variables.incrementVariablesOnItem();
                        variables.incrementVariablesOnCopy();
                        if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                        {
                                variables.incrementVariablesOnPage();
                        }
                }
        }


        void PageRenderer::printCollatedMergePage( QPainter* painter, int iPage ) const
        {
                printCropMarks( painter );

                int iCopy = 0;
                int iItem = mStartItem;
                int iCurrentPage = 0;

                auto records = mMerge->selectedRecords();
                int iRecord = 0;
                int nRecords = records.size();

                if ( nRecords == 0 )
                {
                        return;
                }

                Variables variables( mModel->constVariables() );
                applyVariableStartValues( variables );

                while ( (iCopy < mNCopies) && (iCurrentPage <= iPage) )
                {
                        if ( iCurrentPage == iPage )
                        {
                                int i = iItem % mNItemsPerPage;

                                painter->save();

                                painter->translate( mOrigins[i].x().pt(), mOrigins[i].y().pt() );

                                painter->save();

                                clipLabel( painter );
                                printLabel( painter, records[iRecord], variables );

                                painter->restore();  // From before clip

                                printOutline( painter );

                                painter->restore();  // From before translation
                        }

                        // Next record
                        iRecord = (iRecord + 1) % nRecords;
                        if ( iRecord == 0 )
                        {
                                iCopy++;
                                if ( mAreGroupsContiguous )
                                {
                                        iItem++;
                                }
                                else
                                {
                                        iItem = iCopy*mNPagesPerGroup*mNItemsPerPage + mStartItem;
                                }
                        }
                        else
                        {
                                iItem++;
                        }
                        iCurrentPage = iItem / mNItemsPerPage;

                        // User variable book keeping
                        variables.incrementVariablesOnItem();
                        if ( iRecord == 0 )
                        {
                                variables.incrementVariablesOnCopy();
                        }
                        if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                        {
                                variables.incrementVariablesOnPage();
                        }
                }
        }


        void PageRenderer::printUnCollatedMergePage( QPainter* painter, int iPage ) const
        {
                printCropMarks( painter );

                int iCopy = 0;
                int iItem = mStartItem;
                int iCurrentPage = 0;

                auto records = mMerge->selectedRecords();
                int iRecord = 0;
                int nRecords = records.size();

                if ( nRecords == 0 )
                {
                        return;
                }

                Variables variables( mModel->constVariables() );
                applyVariableStartValues( variables );

                while ( (iRecord < nRecords) && (iCurrentPage <= iPage) )
                {
                        if ( iCurrentPage == iPage )
                        {
                                int i = iItem % mNItemsPerPage;

                                painter->save();

                                painter->translate( mOrigins[i].x().pt(), mOrigins[i].y().pt() );

                                painter->save();

                                clipLabel( painter );
                                printLabel( painter, records[iRecord], variables );

                                painter->restore();  // From before clip

                                printOutline( painter );

                                painter->restore();  // From before translation
                        }

                        // Next copy
                        iCopy = (iCopy + 1) % mNCopies;
                        if ( iCopy == 0 )
                        {
                                iRecord++;
                                if ( mAreGroupsContiguous )
                                {
                                        iItem++;
                                }
                                else
                                {
                                        iItem = iRecord*mNPagesPerGroup*mNItemsPerPage + mStartItem;
                                }
                        }
                        else
                        {
                                iItem++;
                        }
                        iCurrentPage = iItem / mNItemsPerPage;

                        // User variable book keeping
                        variables.incrementVariablesOnItem();
                        variables.incrementVariablesOnCopy();
                        if ( iCopy == 0 )
                        {
                                variables.resetOnCopyVariables();
                        }
                        if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                        {
                                variables.incrementVariablesOnPage();
                        }
                }
        }


        ///
        /// Start selected variables from overridden values on this render copy.
        /// Runtime only ("Continue numbering from the last job"): the model's
        /// variables are copied first, so nothing is written back to the model
        /// or to saved files.
        ///
        void PageRenderer::applyVariableStartValues( Variables& variables ) const
        {
                for ( auto it = mVariableStartValues.constBegin(); it != mVariableStartValues.constEnd(); ++it )
                {
                        if ( variables.hasVariable( it.key() ) )
                        {
                                variables[it.key()].setInitialValue( it.value() );
                                variables[it.key()].resetValue();
                        }
                }
        }


        ///
        /// Where each user variable ends after the whole current job.  The walks
        /// below mirror printSimplePage(), printCollatedMergePage() and
        /// printUnCollatedMergePage() exactly -- same geometry, same per-item /
        /// per-copy / per-page bookkeeping -- minus the drawing.  Keep them in
        /// sync with those functions.
        ///
        QMap<QString,QString> PageRenderer::simulatedVariableEndValues() const
        {
                QMap<QString,QString> endValues;

                if ( !mModel )
                {
                        return endValues;
                }

                Variables variables( mModel->constVariables() );
                applyVariableStartValues( variables );

                if ( !mIsMerge || !mMerge )
                {
                        // Simple project -- mirrors printSimplePage()
                        int iCopy = 0;
                        int iItem = mStartItem;

                        while ( iCopy < mNCopies )
                        {
                                iCopy++;
                                iItem++;

                                variables.incrementVariablesOnItem();
                                variables.incrementVariablesOnCopy();
                                if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                                {
                                        variables.incrementVariablesOnPage();
                                }
                        }
                }
                else if ( mIsCollated )
                {
                        // Collated merge project -- mirrors printCollatedMergePage()
                        auto records = mMerge->selectedRecords();
                        int nRecords = records.size();

                        if ( nRecords > 0 )
                        {
                                int iCopy = 0;
                                int iItem = mStartItem;
                                int iRecord = 0;

                                while ( iCopy < mNCopies )
                                {
                                        iRecord = (iRecord + 1) % nRecords;
                                        if ( iRecord == 0 )
                                        {
                                                iCopy++;
                                                if ( mAreGroupsContiguous )
                                                {
                                                        iItem++;
                                                }
                                                else
                                                {
                                                        iItem = iCopy*mNPagesPerGroup*mNItemsPerPage + mStartItem;
                                                }
                                        }
                                        else
                                        {
                                                iItem++;
                                        }

                                        variables.incrementVariablesOnItem();
                                        if ( iRecord == 0 )
                                        {
                                                variables.incrementVariablesOnCopy();
                                        }
                                        if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                                        {
                                                variables.incrementVariablesOnPage();
                                        }
                                }
                        }
                }
                else
                {
                        // Un-collated merge project -- mirrors printUnCollatedMergePage()
                        auto records = mMerge->selectedRecords();
                        int nRecords = records.size();

                        if ( nRecords > 0 && mNCopies > 0 )
                        {
                                int iCopy = 0;
                                int iItem = mStartItem;
                                int iRecord = 0;

                                while ( iRecord < nRecords )
                                {
                                        iCopy = (iCopy + 1) % mNCopies;
                                        if ( iCopy == 0 )
                                        {
                                                iRecord++;
                                                if ( mAreGroupsContiguous )
                                                {
                                                        iItem++;
                                                }
                                                else
                                                {
                                                        iItem = iRecord*mNPagesPerGroup*mNItemsPerPage + mStartItem;
                                                }
                                        }
                                        else
                                        {
                                                iItem++;
                                        }

                                        variables.incrementVariablesOnItem();
                                        variables.incrementVariablesOnCopy();
                                        if ( iCopy == 0 )
                                        {
                                                variables.resetOnCopyVariables();
                                        }
                                        if ( (iItem % mNItemsPerPage) == 0 /* starting a new page */ )
                                        {
                                                variables.incrementVariablesOnPage();
                                        }
                                }
                        }
                }

                for ( const auto& v : variables )
                {
                        endValues.insert( v.name(), v.value() );
                }

                return endValues;
        }


        void PageRenderer::printCropMarks( QPainter* painter ) const
        {
                if ( mPrintCropMarks )
                {
                        painter->save();

                        painter->setBrush( QBrush( Qt::NoBrush ) );
                        painter->setPen( QPen( labelOutlineColor, labelOutlineWidth ) );

                        Distance w = mModel->frame()->w();
                        Distance h = mModel->frame()->h();

                        for ( auto& layout : mModel->frame()->layouts() )
                        {
                                Distance xMin = layout.x0();
                                Distance yMin = layout.y0();
                                Distance xMax = layout.x0() + layout.dx()*(layout.nx()-1) + w;
                                Distance yMax = layout.y0() + layout.dy()*(layout.ny()-1) + h;

                                for ( int ix = 0; ix < layout.nx(); ix++ )
                                {
                                        Distance x1 = xMin + ix*layout.dx();
                                        Distance x2 = x1 + w;

                                        Distance y1 = max( yMin-tickOffset, Distance::pt(0) );
                                        Distance y2 = max( y1-tickLength, Distance::pt(0) );

                                        Distance y3 = min( yMax+tickOffset, mModel->tmplate().pageHeight() );
                                        Distance y4 = min( y3+tickLength, mModel->tmplate().pageHeight() );

                                        painter->drawLine( x1.pt(), y1.pt(), x1.pt(), y2.pt() );
                                        painter->drawLine( x2.pt(), y1.pt(), x2.pt(), y2.pt() );
                                        painter->drawLine( x1.pt(), y3.pt(), x1.pt(), y4.pt() );
                                        painter->drawLine( x2.pt(), y3.pt(), x2.pt(), y4.pt() );
                                }

                                for ( int iy = 0; iy < layout.ny(); iy++ )
                                {
                                        Distance y1 = yMin + iy*layout.dy();
                                        Distance y2 = y1 + h;

                                        Distance x1 = max( xMin-tickOffset, Distance::pt(0) );
                                        Distance x2 = max( x1-tickLength, Distance::pt(0) );

                                        Distance x3 = min( xMax+tickOffset, mModel->tmplate().pageWidth() );
                                        Distance x4 = min( x3+tickLength, mModel->tmplate().pageWidth() );

                                        painter->drawLine( x1.pt(), y1.pt(), x2.pt(), y1.pt() );
                                        painter->drawLine( x1.pt(), y2.pt(), x2.pt(), y2.pt() );
                                        painter->drawLine( x3.pt(), y1.pt(), x4.pt(), y1.pt() );
                                        painter->drawLine( x3.pt(), y2.pt(), x4.pt(), y2.pt() );
                                }
                        }

                        painter->restore();
                }
        }


        void PageRenderer::printOutline( QPainter* painter ) const
        {
                if ( mPrintOutlines )
                {
                        painter->save();

                        painter->setBrush( QBrush( Qt::NoBrush ) );
                        painter->setPen( QPen( labelOutlineColor, labelOutlineWidth ) );

                        painter->drawPath( mModel->frame()->path() );

                        painter->restore();
                }
        }


        void PageRenderer::clipLabel( QPainter* painter ) const
        {
                painter->setClipPath( mModel->frame()->clipPath() );
        }


        void PageRenderer::printLabel( QPainter*            painter,
                                       const merge::Record& record,
                                       Variables&           variables ) const
        {
                painter->save();

                if ( mModel->rotate() )
                {
                        painter->rotate( -90.0 );
                        painter->translate( -mModel->w().pt(), 0 );
                }

                if ( mPrintReverse )
                {
                        painter->translate( mModel->w().pt(), 0 );
                        painter->scale( -1, 1 );
                }

                mModel->draw( painter, false, record, variables );

                painter->restore();
        }

}
