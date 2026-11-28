//  TestDataInDesigner.cpp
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

#include "TestDataInDesigner.hpp"

#include "AppearanceModel.hpp"
#include "FillView.hpp"
#include "LabelEditor.hpp"
#include "MainWindow.hpp"
#include "ribbon/ContentPanel.hpp"

#include "barcode/Backends.hpp"
#include "merge/Factory.hpp"
#include "model/ColumnMatcher.hpp"
#include "model/Db.hpp"
#include "model/ExternalDataSource.hpp"
#include "model/FieldBinding.hpp"
#include "model/FrameRect.hpp"
#include "model/Model.hpp"
#include "model/ModelBarcodeObject.hpp"
#include "model/ModelImageObject.hpp"
#include "model/ModelTextObject.hpp"
#include "model/Settings.hpp"
#include "model/Template.hpp"
#include "model/Variable.hpp"
#include "model/XmlLabelCreator.hpp"
#include "model/XmlLabelParser.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QLabel>
#include <QMimeData>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolButton>

#include <memory>

using namespace glabels;
using namespace glabels::model;


namespace
{

        Template makeTemplate()
        {
                Template tmpl( "Test", "DATA-1", "Data test label",
                               "US-Letter", Distance::in( 8.5 ), Distance::in( 11.0 ) );
                FrameRect frame( Distance::pt( 240 ), Distance::pt( 160 ),
                                 Distance::pt( 6 ), Distance::pt( 0 ), Distance::pt( 0 ) );
                frame.addLayout( Layout( 1, 1, Distance::pt( 36 ), Distance::pt( 36 ),
                                         Distance::pt( 240 ), Distance::pt( 160 ) ) );
                tmpl.addFrame( frame );
                return tmpl;
        }


        ExternalDataSource makeSheetSource()
        {
                ExternalDataSource src;
                src.kind           = ExternalSourceKind::GoogleSheets;
                src.spreadsheetId  = QStringLiteral( "1BxiMVs0XRA5nFMdKvBdBZjgmUUqptlbs74OgvE2upms" );
                src.googleAuthMode = GoogleAuthMode::PublicLink;
                src.refreshOnOpen = false;       // never reach for the network from a test
                src.refreshBeforePrint = false;
                return src;
        }


        void dropMime( QWidget* target, const QPointF& pos, QMimeData& mime,
                       Qt::KeyboardModifiers mods = Qt::NoModifier );

        void dropColumn( QWidget* target, const QPointF& pos, const QString& column,
                         Qt::KeyboardModifiers mods = Qt::NoModifier )
        {
                QMimeData mime;
                mime.setData( ribbon::ContentPanel::columnMimeType(), column.toUtf8() );
                mime.setText( QStringLiteral( "${%1}" ).arg( column ) );
                dropMime( target, pos, mime, mods );
        }


        void dropMime( QWidget* target, const QPointF& pos, QMimeData& mime,
                       Qt::KeyboardModifiers mods )
        {
                QDragEnterEvent enter( pos.toPoint(), Qt::CopyAction, &mime, Qt::LeftButton, mods );
                QCoreApplication::sendEvent( target, &enter );
                QDragMoveEvent move( pos.toPoint(), Qt::CopyAction, &mime, Qt::LeftButton, mods );
                QCoreApplication::sendEvent( target, &move );
                QDropEvent drop( pos, Qt::CopyAction, &mime, Qt::LeftButton, mods );
                QCoreApplication::sendEvent( target, &drop );
                QCoreApplication::processEvents();
        }


        QPointF centerOf( const LabelEditor* editor, const ModelObject* obj )
        {
                return editor->labelToWidget( QPointF( obj->x0().pt() + obj->w().pt() / 2.0,
                                                       obj->y0().pt() + obj->h().pt() / 2.0 ) );
        }

}


void TestDataInDesigner::initTestCase()
{
        QCoreApplication::setOrganizationName( QStringLiteral( "glabels-test-data-in-designer" ) );
        QCoreApplication::setApplicationName( QStringLiteral( "TestDataInDesigner" ) );

        Settings::init();
        Db::init();
        merge::Factory::init();
        barcode::Backends::init();
        AppearanceModel::init();

        auto* mime = new QMimeData();
        mime->setText( QString() );
        QApplication::clipboard()->setMimeData( mime );
}


void TestDataInDesigner::matcherPrefersChoiceThenNameThenNormalizedAndOnlySuggestsTheRest()
{
        const QStringList columns = { "SKU", "unit_price", "Product Name", "Qty", "Notes" };
        const QMap<QString,QString> none;

        // Same name
        auto m = ColumnMatcher::match( "SKU", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::Exact );
        QCOMPARE( m.column, QStringLiteral( "SKU" ) );

        // Same name, other case
        m = ColumnMatcher::match( "sku", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::CaseInsensitive );
        QCOMPARE( m.column, QStringLiteral( "SKU" ) );

        // Same name ignoring spaces, underscores and punctuation
        m = ColumnMatcher::match( "Unit price", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::Normalized );
        QCOMPARE( m.column, QStringLiteral( "unit_price" ) );
        QVERIFY( m.isApplied() );

        m = ColumnMatcher::match( "productname", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::Normalized );
        QCOMPARE( m.column, QStringLiteral( "Product Name" ) );

        // A looser resemblance is only a suggestion: it is NOT applied
        m = ColumnMatcher::match( "price", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::Suggested );
        QCOMPARE( m.column, QStringLiteral( "unit_price" ) );
        QVERIFY( !m.isApplied() );

        // Nothing resembles it
        m = ColumnMatcher::match( "weight", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::None );
        QVERIFY( m.column.isEmpty() );

        // Very short names are never suggested (too many accidental hits)
        m = ColumnMatcher::match( "no", columns, none );
        QCOMPARE( m.kind, ColumnMatch::Kind::None );

        // An explicit choice wins over a name match
        QMap<QString,QString> chosen;
        chosen.insert( "SKU", "Notes" );
        m = ColumnMatcher::match( "SKU", columns, chosen );
        QCOMPARE( m.kind, ColumnMatch::Kind::Mapped );
        QCOMPARE( m.column, QStringLiteral( "Notes" ) );

        // Columns that carry the quantity or the print flag are not offered as unused
        const auto matches = ColumnMatcher::matchAll( { "SKU" }, columns, none );
        QCOMPARE( ColumnMatcher::unusedColumns( columns, matches ),
                  QStringList( { "unit_price", "Product Name", "Notes" } ) );
}


void TestDataInDesigner::matcherBlankAndMissingChoice()
{
        const QStringList columns = { "SKU", "Name" };

        // "Leave blank": the field has no column even though one has its name
        QMap<QString,QString> map;
        map.insert( "SKU", QString() );
        auto m = ColumnMatcher::match( "SKU", columns, map );
        QCOMPARE( m.kind, ColumnMatch::Kind::Blank );
        QVERIFY( !m.isApplied() );

        // The chosen column was removed from the sheet: fall back to matching by name
        map.clear();
        map.insert( "Name", "Gone" );
        m = ColumnMatcher::match( "Name", columns, map );
        QCOMPARE( m.kind, ColumnMatch::Kind::Exact );
        QCOMPARE( m.column, QStringLiteral( "Name" ) );

        // ... and when that fails too, it needs a column again
        map.clear();
        map.insert( "Colour", "Gone" );
        m = ColumnMatcher::match( "Colour", columns, map );
        QCOMPARE( m.kind, ColumnMatch::Kind::None );
}


void TestDataInDesigner::quantityAndPrintColumnsAreRecognisedByName()
{
        // Names people use for the quantity column
        QVERIFY( ColumnMatcher::isQuantityColumn( "Qty" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "quantity" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "  Quantity  " ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Copies" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Count" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Labels" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Number of labels" ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Qty." ) );

        // Names people use for the print flag
        QVERIFY( ColumnMatcher::isPrintFlagColumn( "Print" ) );
        QVERIFY( ColumnMatcher::isPrintFlagColumn( "print?" ) );
        QVERIFY( ColumnMatcher::isPrintFlagColumn( "Print " ) );

        // Ordinary data columns are not control columns
        QVERIFY( !ColumnMatcher::isControlColumn( "SKU" ) );
        QVERIFY( !ColumnMatcher::isControlColumn( "Unit price" ) );
        QVERIFY( !ColumnMatcher::isQuantityColumn( "Quantity of stock" ) );
        QVERIFY( !ColumnMatcher::isPrintFlagColumn( "Printer" ) );

        // A quantity name the label uses as a field stays data; exact "Qty" is unchanged
        const QStringList fields = { "count", "SKU" };
        QVERIFY( !ColumnMatcher::isQuantityColumn( "Count", fields ) );
        QVERIFY( !ColumnMatcher::isQuantityColumn( "Number_of_labels", { "number of labels" } ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Copies", fields ) );
        QVERIFY( ColumnMatcher::isQuantityColumn( "Qty", fields ) );

        // The column that carries the quantity, with the old names as the fallback
        const QStringList columns = { "SKU", "Copies", "Print?" };
        QCOMPARE( ColumnMatcher::quantityColumn( columns ), QStringLiteral( "Copies" ) );
        QCOMPARE( ColumnMatcher::printFlagColumn( columns ), QStringLiteral( "Print?" ) );
        QCOMPARE( ColumnMatcher::quantityColumn( { "SKU" } ), QStringLiteral( "Qty" ) );
        QCOMPARE( ColumnMatcher::printFlagColumn( { "SKU" } ), QStringLiteral( "Print" ) );
        QCOMPARE( ColumnMatcher::quantityColumn( { "Count" }, { "count" } ), QStringLiteral( "Qty" ) );
}


void TestDataInDesigner::columnMapSurvivesSaveAndLoad()
{
        Model model;
        model.setTmplate( makeTemplate() );

        ExternalDataSource src = makeSheetSource();
        src.columnMap.insert( QStringLiteral( "price" ),  QStringLiteral( "Unit price" ) );
        src.columnMap.insert( QStringLiteral( "note" ),   QString() );   // left blank on purpose
        src.columnMap.insert( QStringLiteral( "a&b <c>" ), QStringLiteral( "Quote \"x\"" ) );
        model.setExternalDataSource( src );

        QByteArray xml;
        XmlLabelCreator::writeBuffer( &model, xml );
        QVERIFY( xml.contains( "<Column" ) );

        std::unique_ptr<Model> parsed( XmlLabelParser::readBuffer( xml ) );
        QVERIFY( parsed != nullptr );
        QCOMPARE( parsed->externalDataSource().columnMap, src.columnMap );
        QCOMPARE( parsed->externalDataSource(), src );

        // A file without any <Column> element still loads (files from before this feature)
        ExternalDataSource plain = makeSheetSource();
        model.setExternalDataSource( plain );
        xml.clear();
        XmlLabelCreator::writeBuffer( &model, xml );
        QVERIFY( !xml.contains( "<Column" ) );
        std::unique_ptr<Model> parsedPlain( XmlLabelParser::readBuffer( xml ) );
        QVERIFY( parsedPlain != nullptr );
        QVERIFY( parsedPlain->externalDataSource().columnMap.isEmpty() );
}


void TestDataInDesigner::fieldBindingsKnowComputedConstantAndUnusedFields()
{
        Model model;
        model.setTmplate( makeTemplate() );

        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${sku} ${price} ${n} ${site} ${note:=none}" ) );
        model.addObject( text );

        // A counter (computed), a constant, and a blank variable nothing on the label uses yet
        model.variables().addVariable( Variable( Variable::Type::INTEGER, "n", "1", Variable::Increment::PER_ITEM ) );
        model.variables().addVariable( Variable( Variable::Type::STRING, "site", "Dock 4" ) );
        model.variables().addVariable( Variable( Variable::Type::STRING, "spare", QString() ) );

        const QStringList columns = { "SKU", "Unit Price" };
        const auto bindings = FieldBindings::compute( model, columns );

        auto find = [&]( const QString& name ) -> FieldBinding {
                for ( const auto& b : bindings ) { if ( b.field == name ) { return b; } }
                return FieldBinding();
        };

        QVERIFY( find( "sku" ).match.isApplied() );
        QVERIFY( !find( "sku" ).needsColumn() );

        // "Unit Price" is not "price" (normalised "unitprice" != "price"): only a suggestion
        QVERIFY( !find( "price" ).match.isApplied() );
        QCOMPARE( find( "price" ).match.kind, ColumnMatch::Kind::Suggested );
        QVERIFY( find( "price" ).needsColumn() );

        QVERIFY( find( "n" ).isComputed );
        QVERIFY( !find( "n" ).needsColumn() );

        QVERIFY( find( "site" ).isConstant );
        QVERIFY( !find( "site" ).needsColumn() );

        QVERIFY( find( "note" ).isConstant );                    // has a :=default
        QVERIFY( !find( "note" ).needsColumn() );

        QVERIFY( find( "spare" ).needsColumn() );                // blank variable, nothing fills it
        QVERIFY( !find( "spare" ).isUsed );

        QStringList needs;
        for ( const auto& b : FieldBindings::needingColumn( bindings ) ) { needs.append( b.field ); }
        needs.sort();
        QCOMPARE( needs, QStringList( { "price", "spare" } ) );
}


void TestDataInDesigner::fieldsComeFromBarcodeAndImageToo()
{
        Model model;
        model.setTmplate( makeTemplate() );

        auto* barcode = new ModelBarcodeObject();
        barcode->setBcData( QStringLiteral( "${code}" ) );
        model.addObject( barcode );

        auto* image = new ModelImageObject();
        image->setFilenameNode( TextNode( true, QStringLiteral( "photo" ) ) );
        model.addObject( image );

        const QStringList names = FieldBindings::fieldNames( model );
        QVERIFY( names.contains( QStringLiteral( "code" ) ) );
        QVERIFY( names.contains( QStringLiteral( "photo" ) ) );
}


void TestDataInDesigner::dropCaptionTextDescribesWhatTheDropDoes()
{
        // The captions say what bindFieldAt does to each kind of drop target
        ModelTextObject text;
        ModelBarcodeObject barcode;
        ModelImageObject image;

        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), nullptr ),
                  QStringLiteral( "Add “SKU”" ) );
        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), &text ),
                  QStringLiteral( "Replace text with “SKU”" ) );
        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), &text,
                                                LabelEditor::DropPlacement::After ),
                  QStringLiteral( "Add “SKU” after the text" ) );
        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), &text,
                                                LabelEditor::DropPlacement::Before ),
                  QStringLiteral( "Add “SKU” before the text" ) );
        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), &barcode ),
                  QStringLiteral( "Bind barcode to “SKU”" ) );
        QCOMPARE( LabelEditor::dropCaptionText( QStringLiteral( "SKU" ), &image ),
                  QStringLiteral( "Use “SKU” as image file" ) );
}


void TestDataInDesigner::dropOnObjectsBindsThemAndDropOnEmptyLabelCreatesText()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );

        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "Price:" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 90 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        auto* barcode = new ModelBarcodeObject();
        barcode->setPosition( Distance::pt( 20 ), Distance::pt( 60 ) );
        barcode->setSize( Distance::pt( 120 ), Distance::pt( 50 ) );
        mdl->addObject( barcode );

        auto* image = new ModelImageObject();
        image->setPosition( Distance::pt( 150 ), Distance::pt( 20 ) );
        image->setSize( Distance::pt( 60 ), Distance::pt( 60 ) );
        mdl->addObject( image );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        LabelEditor* editor = win.labelEditor();
        QVERIFY( editor );

        // Onto a text object: a plain drop replaces the existing text with the field
        dropColumn( editor, centerOf( editor, text ), QStringLiteral( "Unit price" ) );
        QCOMPARE( text->text(), QStringLiteral( "${Unit price}" ) );

        // Onto a barcode: its data becomes the field
        dropColumn( editor, centerOf( editor, barcode ), QStringLiteral( "SKU" ) );
        QCOMPARE( barcode->bcData(), QStringLiteral( "${SKU}" ) );

        // Onto an image: its file name becomes the field
        dropColumn( editor, centerOf( editor, image ), QStringLiteral( "Photo" ) );
        QVERIFY( image->filenameNode().isField() );
        QCOMPARE( image->filenameNode().data(), QStringLiteral( "Photo" ) );

        // Onto empty label: a new text object holding the field, selected
        const int before = mdl->objectList().size();
        dropColumn( editor, editor->labelToWidget( QPointF( 180, 130 ) ), QStringLiteral( "Notes" ) );
        QCOMPARE( mdl->objectList().size(), before + 1 );
        auto* created = dynamic_cast<ModelTextObject*>( mdl->objectList().last() );
        QVERIFY( created != nullptr );
        QCOMPARE( created->text(), QStringLiteral( "${Notes}" ) );
        QVERIFY( created->isSelected() );

        // A plain ${field} chip from the Fields list behaves the same way
        {
                QMimeData mime;
                mime.setText( QStringLiteral( "${SKU}" ) );
                dropMime( editor, centerOf( editor, text ), mime );
                QCOMPARE( text->text(), QStringLiteral( "${SKU}" ) );
        }

        // Ordinary text still creates a plain text object, as before
        {
                QMimeData mime;
                mime.setText( QStringLiteral( "hello" ) );
                const int n = mdl->objectList().size();
                dropMime( editor, editor->labelToWidget( QPointF( 100, 140 ) ), mime );
                QCOMPARE( mdl->objectList().size(), n + 1 );
        }
}


void TestDataInDesigner::shiftDropAppendsOrPrependsToATextObject()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );

        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "Price:" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 160 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        LabelEditor* editor = win.labelEditor();
        QVERIFY( editor );

        // Shift + right half: the token goes after the existing text
        const QPointF rightHalf = editor->labelToWidget(
                QPointF( text->x0().pt() + text->w().pt() * 3.0 / 4.0,
                         text->y0().pt() + text->h().pt() / 2.0 ) );
        dropColumn( editor, rightHalf, QStringLiteral( "Unit price" ), Qt::ShiftModifier );
        QCOMPARE( text->text(), QStringLiteral( "Price: ${Unit price}" ) );

        // Shift + left half: the token goes before the existing text
        const QPointF leftHalf = editor->labelToWidget(
                QPointF( text->x0().pt() + text->w().pt() / 4.0,
                         text->y0().pt() + text->h().pt() / 2.0 ) );
        dropColumn( editor, leftHalf, QStringLiteral( "SKU" ), Qt::ShiftModifier );
        QCOMPARE( text->text(), QStringLiteral( "${SKU} Price: ${Unit price}" ) );
}


void TestDataInDesigner::dropIsOneUndoStep()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "A" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 90 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        LabelEditor* editor = win.labelEditor();
        dropColumn( editor, centerOf( editor, text ), QStringLiteral( "SKU" ) );
        QCOMPARE( mdl->objectList().size(), 1 );

        // Undo restores the model from a snapshot, so find the object again
        QAction* undo = nullptr;
        for ( auto* a : win.findChildren<QAction*>() )
        {
                if ( a->shortcut() == QKeySequence( QKeySequence::Undo ) ) { undo = a; break; }
        }
        QVERIFY( undo != nullptr );
        QVERIFY( undo->isEnabled() );
        undo->trigger();
        QCoreApplication::processEvents();

        QCOMPARE( mdl->objectList().size(), 1 );
        auto* restored = dynamic_cast<ModelTextObject*>( mdl->objectList().first() );
        QVERIFY( restored != nullptr );
        QCOMPARE( restored->text(), QStringLiteral( "A" ) );
}


void TestDataInDesigner::dropOnUnmappedPlaceholderRebindsItToTheColumn()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${price}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 90 ), Distance::pt( 24 ) );
        mdl->addObject( text );
        mdl->setExternalDataSource( makeSheetSource() );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        QList<QMap<QString,QString>> rows;
        rows.append( { { "SKU", "A-1" }, { "Unit price", "9.99" } } );
        mdl->setSourceData( { "SKU", "Unit price" }, rows );

        LabelEditor* editor = win.labelEditor();

        // "Unit price" only resembles ${price}: the field still needs a column
        bool priceNeedsColumn = false;
        for ( const auto& b : FieldBindings::compute( *mdl, mdl->sourceColumns() ) )
        {
                if ( b.field == QStringLiteral( "price" ) ) { priceNeedsColumn = b.needsColumn(); }
        }
        QVERIFY( priceNeedsColumn );

        // Dropping it on the lone ${price} rebinds that field instead of adding a second token
        dropColumn( editor, centerOf( editor, text ), QStringLiteral( "Unit price" ) );
        QCOMPARE( text->text(), QStringLiteral( "${price}" ) );
        QCOMPARE( mdl->externalDataSource().columnMap.value( QStringLiteral( "price" ) ),
                  QStringLiteral( "Unit price" ) );

        bool priceStillNeedsColumn = false;
        for ( const auto& b : FieldBindings::compute( *mdl, mdl->sourceColumns() ) )
        {
                if ( b.field == QStringLiteral( "price" ) ) { priceStillNeedsColumn = b.needsColumn(); }
        }
        QVERIFY( !priceStillNeedsColumn );

        // One undo reverses the rebind, text untouched
        QAction* undo = nullptr;
        for ( auto* a : win.findChildren<QAction*>() )
        {
                if ( a->shortcut() == QKeySequence( QKeySequence::Undo ) ) { undo = a; break; }
        }
        QVERIFY( undo != nullptr );
        QVERIFY( undo->isEnabled() );
        undo->trigger();
        QCoreApplication::processEvents();

        QVERIFY( mdl->externalDataSource().columnMap.isEmpty() );
        auto* restored = dynamic_cast<ModelTextObject*>( mdl->objectList().first() );
        QVERIFY( restored != nullptr );
        QCOMPARE( restored->text(), QStringLiteral( "${price}" ) );

        // A ${field} chip that is not a source column is not a rebind: it replaces the text
        {
                QMimeData mime;
                mime.setText( QStringLiteral( "${notacolumn}" ) );
                dropMime( editor, centerOf( editor, restored ), mime );
        }
        auto* afterChip = dynamic_cast<ModelTextObject*>( mdl->objectList().first() );
        QVERIFY( afterChip != nullptr );
        QCOMPARE( afterChip->text(), QStringLiteral( "${notacolumn}" ) );
        QVERIFY( mdl->externalDataSource().columnMap.isEmpty() );
}


void TestDataInDesigner::panelListsColumnsAndOffersChoicesForFieldsThatNeedOne()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU} ${price}" ) );
        mdl->addObject( text );
        mdl->setExternalDataSource( makeSheetSource() );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* panel = win.contentPanel();
        QVERIFY( panel );

        QList<QMap<QString,QString>> rows;
        rows.append( { { "SKU", "A-1" }, { "Unit price", "9.99" }, { "Qty", "2" } } );
        rows.append( { { "SKU", "B-2" }, { "Unit price", "4.50" }, { "Qty", "1" } } );
        mdl->setSourceData( { "SKU", "Unit price", "Qty" }, rows );
        mdl->setFillRows( { { { "SKU", "A-1" }, { "price", "" } }, { { "SKU", "B-2" }, { "price", "" } } } );

        // One row per column, each readable by a screen reader
        auto hasRowFor = [&]( const QString& column )
        {
                for ( auto* w : panel->findChildren<QWidget*>() )
                {
                        if ( w->isVisibleTo( panel ) && w->accessibleName().startsWith( QStringLiteral( "Column %1," ).arg( column ) ) )
                        {
                                return true;
                        }
                }
                return false;
        };
        QTRY_VERIFY_WITH_TIMEOUT( hasRowFor( "SKU" ), 3000 );
        QVERIFY( hasRowFor( "Unit price" ) );
        QVERIFY( hasRowFor( "Qty" ) );

        // ${price} has no column of that name: the panel asks, and suggests "Unit price"
        QComboBox* combo = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( ( combo = [&]() -> QComboBox* {
                for ( auto* c : panel->findChildren<QComboBox*>() )
                {
                        // the panel rebuilds its rows on a timer: ignore rows that are already gone
                        if ( c->isVisibleTo( panel ) && c->accessibleName() == QStringLiteral( "Column for price" ) ) { return c; }
                }
                return nullptr; }() ) != nullptr, 3000 );

        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* b : panel->findChildren<QPushButton*>() )
                {
                        if ( b->isVisibleTo( panel ) && b->text().contains( QStringLiteral( "Unit price" ) ) ) { return true; }
                }
                return false; }(), 3000 );

        // ${SKU} matched by name, so it is not asked about
        for ( auto* c : panel->findChildren<QComboBox*>() )
        {
                QVERIFY( c->accessibleName() != QStringLiteral( "Column for SKU" ) );
        }

        const QString shotDir = qEnvironmentVariable( "GLABELS_THEME_SCREENSHOTS" );
        if ( !shotDir.isEmpty() )
        {
                QDir().mkpath( shotDir );
                win.grab().save( shotDir + QStringLiteral( "/data-panel.png" ) );
        }

        // Choosing a column is reported as (field, column)
        QSignalSpy chosen( panel, &ribbon::ContentPanel::columnChosen );
        const int idx = combo->findData( QStringLiteral( "Unit price" ) );
        QVERIFY( idx > 0 );
        combo->setCurrentIndex( idx );
        QMetaObject::invokeMethod( combo, "activated", Q_ARG( int, idx ) );
        QCOMPARE( chosen.count(), 1 );
        QCOMPARE( chosen.at( 0 ).at( 0 ).toString(), QStringLiteral( "price" ) );
        QCOMPARE( chosen.at( 0 ).at( 1 ).toString(), QStringLiteral( "Unit price" ) );

        // The window records it in the model as an undoable step, and the question goes away
        QTRY_COMPARE_WITH_TIMEOUT( mdl->externalDataSource().columnMap.value( "price" ), QStringLiteral( "Unit price" ), 3000 );
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* c : panel->findChildren<QComboBox*>() )
                {
                        if ( c->isVisibleTo( panel ) && c->accessibleName() == QStringLiteral( "Column for price" ) ) { return false; }
                }
                return true; }(), 3000 );
}


void TestDataInDesigner::panelEmptyStateOffersToConnect()
{
        // A panel on its own: in the main window the button opens the (modal) connection dialog.
        Model model;
        model.setTmplate( makeTemplate() );

        ribbon::ContentPanel standalone;
        standalone.setModel( &model );
        standalone.resize( 300, 700 );
        standalone.show();
        // Without a source the panel opens on the Object tab; the Data tab is one click away
        standalone.revealDataSection();
        QCoreApplication::processEvents();
        auto* panel = &standalone;

        QSignalSpy connectSpy( panel, &ribbon::ContentPanel::connectSourceRequested );
        QPushButton* sheets = nullptr;
        for ( auto* b : panel->findChildren<QPushButton*>() )
        {
                if ( b->isVisibleTo( panel ) && b->text() == QStringLiteral( "Google Sheets..." ) ) { sheets = b; }
        }
        QVERIFY( sheets != nullptr );
        sheets->click();
        QCOMPARE( connectSpy.count(), 1 );
        QCOMPARE( connectSpy.at( 0 ).at( 0 ).value<ExternalSourceKind>(), ExternalSourceKind::GoogleSheets );
}


void TestDataInDesigner::showRowDataChangesWhatTheEditorDraws()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${sku}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 180 ), Distance::pt( 40 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        LabelEditor* editor = win.labelEditor();
        QVERIFY( editor );

        QList<QMap<QString,QString>> rows;
        rows.append( { { "sku", "ROW-ONE" } } );
        rows.append( { { "sku", "ROW-TWO-LONGER" } } );
        mdl->setFillRows( rows );

        const QImage placeholders = editor->grab().toImage();

        editor->setShowRowData( true );
        QCoreApplication::processEvents();
        const QImage rowOne = editor->grab().toImage();
        QVERIFY( rowOne != placeholders );

        editor->setPreviewRow( 1 );
        QCoreApplication::processEvents();
        const QImage rowTwo = editor->grab().toImage();
        QVERIFY( rowTwo != rowOne );

        editor->setShowRowData( false );
        QCoreApplication::processEvents();
        QCOMPARE( editor->grab().toImage(), placeholders );
}


void TestDataInDesigner::showRowDataOutlinesFieldsThatHaveNoColumn()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${sku}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 180 ), Distance::pt( 40 ) );
        mdl->addObject( text );

        // The row carries no value for ${sku}, so the object renders empty either way.
        // Mapping the field to "leave blank" is a choice: no warning.  No mapping at all
        // means the field needs a column: the editor outlines the object.
        ExternalDataSource blank = makeSheetSource();
        blank.columnMap.insert( QStringLiteral( "sku" ), QString() );
        mdl->setExternalDataSource( blank );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        LabelEditor* editor = win.labelEditor();
        QVERIFY( editor );

        QList<QMap<QString,QString>> rows;
        rows.append( { { "sku", "" } } );
        mdl->setFillRows( rows );

        editor->setShowRowData( true );
        QCoreApplication::processEvents();
        const QImage blankOn = editor->grab().toImage();

        mdl->setExternalDataSource( makeSheetSource() );
        QCoreApplication::processEvents();
        const QImage unmappedOn = editor->grab().toImage();
        QVERIFY( unmappedOn != blankOn );

        // The outline belongs to Show row data: with placeholders shown there is none
        editor->setShowRowData( false );
        QCoreApplication::processEvents();
        const QImage unmappedOff = editor->grab().toImage();

        mdl->setExternalDataSource( blank );
        QCoreApplication::processEvents();
        const QImage blankOff = editor->grab().toImage();
        QCOMPARE( unmappedOff, blankOff );
}


///
/// Importing a CSV file links it as a saved File data source: the panel lists its columns,
/// says which file they came from, asks for a column for a field that matches none by name,
/// offers Refresh / Settings... / Unlink file, and columns still drop onto the label.
///
void TestDataInDesigner::fileImportListsColumnsAndNeedsAColumn()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath = dir.filePath( QStringLiteral( "customers.csv" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU,Unit price,Notes\nA-1,9.99,\"handle with care\"\nB-2,4.50,fragile\n" ) > 0 );
        }

        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU} ${price}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 150 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* fill = win.findChild<FillView*>();
        QVERIFY( fill != nullptr );
        QVERIFY( fill->importFile( csvPath ) );
        QCoreApplication::processEvents();

        // The file is a saved File source; its header is the column list and first row holds samples
        QCOMPARE( mdl->externalDataSource().kind, ExternalSourceKind::File );
        QVERIFY( mdl->externalDataSource().isValid() );
        QCOMPARE( mdl->externalDataSource().filePath, QDir::cleanPath( csvPath ) );
        QCOMPARE( mdl->externalDataSource().fileFormat, QStringLiteral( "csv" ) );
        QCOMPARE( mdl->externalDataSource().summaryText(), QStringLiteral( "File: customers.csv" ) );
        QCOMPARE( mdl->sourceColumns(), QStringList( { QStringLiteral( "SKU" ),
                                                        QStringLiteral( "Unit price" ),
                                                        QStringLiteral( "Notes" ) } ) );
        QCOMPARE( mdl->sourceRows().first().value( QStringLiteral( "SKU" ) ), QStringLiteral( "A-1" ) );

        auto* panel = win.contentPanel();
        QVERIFY( panel != nullptr );

        // One row per column: ${SKU} is on the label, the others are not
        auto rowFor = [&]( const QString& column ) -> QWidget*
        {
                for ( auto* w : panel->findChildren<QWidget*>() )
                {
                        if ( w->isVisibleTo( panel ) &&
                             w->accessibleName().startsWith( QStringLiteral( "Column %1," ).arg( column ) ) )
                        {
                                return w;
                        }
                }
                return nullptr;
        };
        QTRY_VERIFY_WITH_TIMEOUT( rowFor( QStringLiteral( "SKU" ) ) != nullptr, 3000 );
        QVERIFY( rowFor( QStringLiteral( "Unit price" ) ) != nullptr );
        QVERIFY( rowFor( QStringLiteral( "Notes" ) ) != nullptr );
        QCOMPARE( rowFor( QStringLiteral( "SKU" ) )->accessibleName(), QStringLiteral( "Column SKU, sample A-1, On label" ) );
        QCOMPARE( rowFor( QStringLiteral( "Unit price" ) )->accessibleName(),
                  QStringLiteral( "Column Unit price, sample 9.99, Not on label" ) );

        // The panel says which file the rows came from
        bool fileNamed = false;
        for ( auto* l : panel->findChildren<QLabel*>() )
        {
                if ( l->isVisibleTo( panel ) && l->text().contains( QStringLiteral( "File: customers.csv" ) ) )
                {
                        fileNamed = true;
                }
        }
        QVERIFY( fileNamed );

        // ${price} matches no column by name: the panel asks which column fills it
        QComboBox* combo = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( ( combo = [&]() -> QComboBox* {
                for ( auto* c : panel->findChildren<QComboBox*>() )
                {
                        if ( c->isVisibleTo( panel ) && c->accessibleName() == QStringLiteral( "Column for price" ) )
                        {
                                return c;
                        }
                }
                return nullptr; }() ) != nullptr, 3000 );
        QVERIFY( combo->findData( QStringLiteral( "Unit price" ) ) > 0 );

        bool suggestionShown = false;
        for ( auto* b : panel->findChildren<QPushButton*>() )
        {
                if ( b->isVisibleTo( panel ) && b->text().contains( QStringLiteral( "Unit price" ) ) )
                {
                        suggestionShown = true;
                }
        }
        QVERIFY( suggestionShown );

        // The Data tab carries the count
        auto* tabs = panel->findChild<QTabBar*>();
        QVERIFY( tabs != nullptr );
        QTRY_VERIFY_WITH_TIMEOUT( tabs->tabText( 1 ).contains( QStringLiteral( "1 to map" ) ), 3000 );

        // The buttons for a saved File source: Refresh, Settings..., and Unlink file
        bool unlinkFileShown = false;
        bool settingsShown = false;
        for ( auto* b : panel->findChildren<QPushButton*>() )
        {
                if ( !b->isVisibleTo( panel ) ) { continue; }
                if ( b->text() == QStringLiteral( "Unlink file" ) ) { unlinkFileShown = true; }
                if ( b->text() == QStringLiteral( "Settings..." ) ) { settingsShown = true; }
                QVERIFY( b->text() != QStringLiteral( "Clear rows" ) );
                QVERIFY( b->text() != QStringLiteral( "Disconnect" ) );
        }
        QVERIFY( unlinkFileShown );
        QVERIFY( settingsShown );

        // Dragging a column onto a text object replaces its text with the token
        LabelEditor* editor = win.labelEditor();
        QVERIFY( editor != nullptr );
        dropColumn( editor, centerOf( editor, text ), QStringLiteral( "Unit price" ) );
        QCOMPARE( text->text(), QStringLiteral( "${Unit price}" ) );

        // ... and onto empty label creates a new text object
        const int before = mdl->objectList().size();
        dropColumn( editor, editor->labelToWidget( QPointF( 60, 120 ) ), QStringLiteral( "Notes" ) );
        QCOMPARE( mdl->objectList().size(), before + 1 );
        auto* created = dynamic_cast<ModelTextObject*>( mdl->objectList().last() );
        QVERIFY( created != nullptr );
        QCOMPARE( created->text(), QStringLiteral( "${Notes}" ) );
}


///
/// Choosing a column for a File source records the choice in the saved ExternalDataSource,
/// marks the label modified, and fills the Fill table.  Refresh re-reads the file;
/// Unlink file clears the rows and removes the saved source.
///
void TestDataInDesigner::fileImportColumnChoiceFillsRowsAndClearRemovesTheSource()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath = dir.filePath( QStringLiteral( "customers.csv" ) );
        auto writeCsv = [&]( const char* content )
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( content ) > 0 );
        };
        writeCsv( "SKU,Unit price\nA-1,9.99\nB-2,4.50\n" );

        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU} ${price}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 150 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* fill = win.findChild<FillView*>();
        QVERIFY( fill != nullptr );
        QVERIFY( fill->importFile( csvPath ) );
        QCoreApplication::processEvents();

        auto* panel = win.contentPanel();
        QVERIFY( panel != nullptr );

        // Before the choice the field has no value in the staged rows
        QVERIFY( !mdl->fillRows().isEmpty() );
        QVERIFY( !mdl->fillRows().first().contains( QStringLiteral( "price" ) ) ||
                 mdl->fillRows().first().value( QStringLiteral( "price" ) ).isEmpty() );

        // Choosing a column saves it into the File source and marks the label modified
        mdl->clearModified();
        QVERIFY( !mdl->isModified() );
        emit panel->columnChosen( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
        QCoreApplication::processEvents();
        QCOMPARE( mdl->externalDataSource().kind, ExternalSourceKind::File );
        QVERIFY( mdl->externalDataSource().isValid() );
        QVERIFY( mdl->isModified() );
        QCOMPARE( mdl->externalDataSource().columnMap.value( QStringLiteral( "price" ) ),
                  QStringLiteral( "Unit price" ) );

        // ... and the Fill table is filled from the file rows
        QTRY_COMPARE_WITH_TIMEOUT( mdl->fillRows().first().value( QStringLiteral( "price" ) ),
                                   QStringLiteral( "9.99" ), 3000 );
        QTRY_COMPARE_WITH_TIMEOUT( mdl->fillRows().last().value( QStringLiteral( "price" ) ),
                                   QStringLiteral( "4.50" ), 3000 );

        // The question goes away, and the mapping shows under "Fields you mapped"
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* c : panel->findChildren<QComboBox*>() )
                {
                        if ( c->isVisibleTo( panel ) &&
                             c->accessibleName() == QStringLiteral( "Column for price" ) ) { return false; }
                }
                return true; }(), 3000 );
        QToolButton* mappedToggle = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( ( mappedToggle = [&]() -> QToolButton* {
                for ( auto* b : panel->findChildren<QToolButton*>() )
                {
                        if ( b->isVisibleTo( panel ) && b->text().contains( QStringLiteral( "Fields you mapped" ) ) )
                        {
                                return b;
                        }
                }
                return nullptr; }() ) != nullptr, 3000 );

        // Refresh re-reads the file: a row added to it shows up, mapped like the others
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text ) );
                QVERIFY( f.write( "C-3,7.25\n" ) > 0 );
        }
        fill->refreshExternalSource();
        QCoreApplication::processEvents();
        QCOMPARE( fill->fillRowCount(), 3 );
        QCOMPARE( mdl->fillRows().size(), 3 );
        QCOMPARE( mdl->fillRows().at( 2 ).value( QStringLiteral( "price" ) ), QStringLiteral( "7.25" ) );
        QCOMPARE( mdl->sourceRows().size(), 3 );

        // Unlink file clears the rows and removes the saved File source
        QVERIFY( QMetaObject::invokeMethod( fill, "onUnlinkExternalSourceClicked" ) );
        QCoreApplication::processEvents();
        QCOMPARE( mdl->externalDataSource().kind, ExternalSourceKind::None );
        QVERIFY( !mdl->externalDataSource().isValid() );
        QVERIFY( mdl->sourceColumns().isEmpty() );
        QVERIFY( mdl->sourceRows().isEmpty() );
        QVERIFY( mdl->fillRows().isEmpty() );
        QVERIFY( mdl->externalDataSource().columnMap.isEmpty() );
        QCOMPARE( fill->fillRowCount(), 0 );

        // The Data tab offers to connect a source again.  The rebuild that notices the unlinked
        // source returns the panel to the Object tab; wait for that, then open the Data tab.
        auto* tabs = panel->findChild<QTabBar*>();
        QVERIFY( tabs != nullptr );
        QTRY_COMPARE_WITH_TIMEOUT( tabs->currentIndex(), 0, 3000 );
        panel->revealDataSection();
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* b : panel->findChildren<QPushButton*>() )
                {
                        if ( b->isVisibleTo( panel ) && b->text() == QStringLiteral( "Google Sheets..." ) )
                        {
                                return true;
                        }
                }
                return false; }(), 3000 );
}


void TestDataInDesigner::fileSourceXmlRoundTripWithColumnChoices()
{
        Model model;
        model.setTmplate( makeTemplate() );

        ExternalDataSource src;
        src.kind               = ExternalSourceKind::File;
        src.filePath           = QStringLiteral( "/tmp/data/inventory.xlsx" );
        src.fileFormat         = QStringLiteral( "xlsx" );
        src.sheetName          = QStringLiteral( "Warehouse A" );
        src.matchKeyField      = QStringLiteral( "SKU" );
        src.refreshOnOpen      = true;
        src.refreshBeforePrint = false;
        src.columnMap.insert( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
        src.columnMap.insert( QStringLiteral( "note" ),  QString() );
        QVERIFY( src.isValid() );
        QVERIFY( src.credentialKey().isEmpty() );
        QCOMPARE( src.summaryText(), QStringLiteral( "File: inventory.xlsx (Warehouse A)" ) );
        model.setExternalDataSource( src );

        QByteArray xml;
        XmlLabelCreator::writeBuffer( &model, xml );
        QVERIFY( xml.contains( "type=\"file\"" ) );
        QVERIFY( xml.contains( "format=\"xlsx\"" ) );
        QVERIFY( xml.contains( "sheet=\"Warehouse A\"" ) );
        QVERIFY( xml.contains( "<Column" ) );

        std::unique_ptr<Model> parsed( XmlLabelParser::readBuffer( xml ) );
        QVERIFY( parsed != nullptr );
        QCOMPARE( parsed->externalDataSource(), src );
        QCOMPARE( parsed->externalDataSource().columnMap, src.columnMap );

        // An unknown ExternalDataSource type (e.g. from a newer build) parses benignly
        QByteArray unknownXml = xml;
        unknownXml.replace( "type=\"file\"", "type=\"future_kind\"" );
        std::unique_ptr<Model> parsedUnknown( XmlLabelParser::readBuffer( unknownXml ) );
        QVERIFY( parsedUnknown != nullptr );
        QCOMPARE( parsedUnknown->externalDataSource().kind, ExternalSourceKind::None );
        QVERIFY( !parsedUnknown->externalDataSource().isValid() );
}


void TestDataInDesigner::fileSourceRelativeAndAbsolutePathResolution()
{
        QTemporaryDir projectDir;
        QTemporaryDir outsideDir;
        QVERIFY( projectDir.isValid() );
        QVERIFY( outsideDir.isValid() );

        QVERIFY( QDir( projectDir.path() ).mkpath( QStringLiteral( "sub" ) ) );

        const QString sameDirCsv = projectDir.filePath( QStringLiteral( "products.csv" ) );
        const QString subDirCsv  = projectDir.filePath( QStringLiteral( "sub/nested.tsv" ) );
        const QString outsideCsv = outsideDir.filePath( QStringLiteral( "elsewhere.csv" ) );
        for ( const QString& p : { sameDirCsv, subDirCsv, outsideCsv } )
        {
                QFile f( p );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU\nA-1\n" ) > 0 );
        }

        const QString labelPath = projectDir.filePath( QStringLiteral( "label.glabels" ) );

        auto saveAndReadXml = [&]( const QString& dataPath, const QString& fmt ) -> QByteArray
        {
                Model m;
                m.setTmplate( makeTemplate() );
                ExternalDataSource src;
                src.kind       = ExternalSourceKind::File;
                src.filePath   = dataPath;
                src.fileFormat = fmt;
                m.setExternalDataSource( src );
                XmlLabelCreator::writeFile( &m, labelPath );

                QFile lf( labelPath );
                if ( !lf.open( QIODevice::ReadOnly ) ) { return {}; }
                return lf.readAll();
        };

        // 1. Same directory -> stored relative ("products.csv") and resolved on load
        const QByteArray sameXml = saveAndReadXml( sameDirCsv, QStringLiteral( "csv" ) );
        QVERIFY( sameXml.contains( "path=\"products.csv\"" ) );
        std::unique_ptr<Model> loadedSame( XmlLabelParser::readFile( labelPath ) );
        QVERIFY( loadedSame != nullptr );
        QCOMPARE( loadedSame->externalDataSource().kind, ExternalSourceKind::File );
        QCOMPARE( QFileInfo( loadedSame->externalDataSource().filePath ).canonicalFilePath(),
                  QFileInfo( sameDirCsv ).canonicalFilePath() );

        // 2. Subdirectory -> stored relative ("sub/nested.tsv") and resolved on load
        const QByteArray subXml = saveAndReadXml( subDirCsv, QStringLiteral( "tsv" ) );
        QVERIFY( subXml.contains( "path=\"sub/nested.tsv\"" ) );
        QVERIFY( subXml.contains( "format=\"tsv\"" ) );
        std::unique_ptr<Model> loadedSub( XmlLabelParser::readFile( labelPath ) );
        QVERIFY( loadedSub != nullptr );
        QCOMPARE( loadedSub->externalDataSource().fileFormat, QStringLiteral( "tsv" ) );
        QCOMPARE( QFileInfo( loadedSub->externalDataSource().filePath ).canonicalFilePath(),
                  QFileInfo( subDirCsv ).canonicalFilePath() );

        // 3. Outside the label's folder -> stored absolute (never "../...") and resolved on load
        const QByteArray outXml = saveAndReadXml( outsideCsv, QStringLiteral( "csv" ) );
        QVERIFY( !outXml.contains( "path=\"../" ) );
        std::unique_ptr<Model> loadedOut( XmlLabelParser::readFile( labelPath ) );
        QVERIFY( loadedOut != nullptr );
        QCOMPARE( QFileInfo( loadedOut->externalDataSource().filePath ).canonicalFilePath(),
                  QFileInfo( outsideCsv ).canonicalFilePath() );
}


void TestDataInDesigner::openingLabelWithFileSourceReReadsCsvAndFillsRows()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath   = dir.filePath( QStringLiteral( "items.csv" ) );
        const QString labelPath = dir.filePath( QStringLiteral( "items.glabels" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU,Unit price,Qty\nA-1,9.99,2\nB-2,4.50,1\n" ) > 0 );
        }

        // Save a label with a File source and a saved column choice
        {
                Model toSave;
                toSave.setTmplate( makeTemplate() );
                auto* text = new ModelTextObject();
                text->setText( QStringLiteral( "${SKU} ${price}" ) );
                text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
                text->setSize( Distance::pt( 150 ), Distance::pt( 24 ) );
                toSave.addObject( text );

                ExternalDataSource src;
                src.kind       = ExternalSourceKind::File;
                src.filePath   = csvPath;
                src.fileFormat = QStringLiteral( "csv" );
                src.columnMap.insert( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
                toSave.setExternalDataSource( src );
                XmlLabelCreator::writeFile( &toSave, labelPath );
        }

        // Reopen the label: FillView::setModel automatically re-reads the CSV and fills rows
        Model* loaded = XmlLabelParser::readFile( labelPath );
        QVERIFY( loaded != nullptr );
        QVERIFY( !loaded->isModified() );

        MainWindow win;
        win.resize( 1440, 900 );
        win.setModel( loaded );
        win.show();
        QCoreApplication::processEvents();

        QVERIFY( !loaded->isModified() );
        QCOMPARE( loaded->externalDataSource().kind, ExternalSourceKind::File );
        QCOMPARE( loaded->sourceColumns(), QStringList( { QStringLiteral( "SKU" ),
                                                          QStringLiteral( "Unit price" ),
                                                          QStringLiteral( "Qty" ) } ) );
        QTRY_COMPARE_WITH_TIMEOUT( loaded->fillRows().size(), qsizetype( 2 ), 3000 );
        QCOMPARE( loaded->fillRows().at( 0 ).value( QStringLiteral( "SKU" ) ), QStringLiteral( "A-1" ) );
        QCOMPARE( loaded->fillRows().at( 0 ).value( QStringLiteral( "price" ) ), QStringLiteral( "9.99" ) );
        QCOMPARE( loaded->fillRows().at( 1 ).value( QStringLiteral( "SKU" ) ), QStringLiteral( "B-2" ) );
        QCOMPARE( loaded->fillRows().at( 1 ).value( QStringLiteral( "price" ) ), QStringLiteral( "4.50" ) );

        auto* panel = win.contentPanel();
        QVERIFY( panel != nullptr );
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* l : panel->findChildren<QLabel*>() )
                {
                        if ( l->isVisibleTo( panel ) && l->text().contains( QStringLiteral( "File: items.csv" ) ) )
                        {
                                return true;
                        }
                }
                return false; }(), 3000 );
}


void TestDataInDesigner::missingFileSourceShowsInlineErrorAndKeepsChoices()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath   = dir.filePath( QStringLiteral( "gone.csv" ) );
        const QString labelPath = dir.filePath( QStringLiteral( "missing.glabels" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU,Unit price\nA-1,9.99\n" ) > 0 );
        }

        // Save label referencing gone.csv with a saved column choice, then delete gone.csv
        {
                Model toSave;
                toSave.setTmplate( makeTemplate() );
                auto* text = new ModelTextObject();
                text->setText( QStringLiteral( "${SKU} ${price}" ) );
                text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
                text->setSize( Distance::pt( 150 ), Distance::pt( 24 ) );
                toSave.addObject( text );

                ExternalDataSource src;
                src.kind       = ExternalSourceKind::File;
                src.filePath   = csvPath;
                src.fileFormat = QStringLiteral( "csv" );
                src.columnMap.insert( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
                toSave.setExternalDataSource( src );
                XmlLabelCreator::writeFile( &toSave, labelPath );
        }
        QVERIFY( QFile::remove( csvPath ) );

        // Opening the label must not crash or open a modal dialog; inline error is shown and choices stay
        Model* loaded = XmlLabelParser::readFile( labelPath );
        QVERIFY( loaded != nullptr );

        MainWindow win;
        win.resize( 1440, 900 );
        win.setModel( loaded );
        win.show();
        QCoreApplication::processEvents();

        QCOMPARE( loaded->externalDataSource().kind, ExternalSourceKind::File );
        QCOMPARE( loaded->externalDataSource().columnMap.value( QStringLiteral( "price" ) ),
                  QStringLiteral( "Unit price" ) );
        QVERIFY( loaded->fillRows().isEmpty() );

        // Inline error shown in the Data panel alongside the Settings... button
        auto* panel = win.contentPanel();
        QVERIFY( panel != nullptr );
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                for ( auto* l : panel->findChildren<QLabel*>() )
                {
                        if ( l->isVisibleTo( panel )
                             && l->text().contains( QStringLiteral( "File not found:" ) )
                             && l->text().contains( QStringLiteral( "gone.csv" ) ) )
                        {
                                return true;
                        }
                }
                return false; }(), 3000 );

        bool settingsBtnFound = false;
        for ( auto* b : panel->findChildren<QPushButton*>() )
        {
                if ( b->isVisibleTo( panel ) && b->text() == QStringLiteral( "Settings..." ) )
                {
                        settingsBtnFound = true;
                }
        }
        QVERIFY( settingsBtnFound );

        // Inline error also shown in the Fill banner
        auto* fill = win.findChild<FillView*>();
        QVERIFY( fill != nullptr );
        bool bannerErrorFound = false;
        for ( auto* l : fill->findChildren<QLabel*>() )
        {
                if ( l->text().contains( QStringLiteral( "File not found:" ) )
                     && l->text().contains( QStringLiteral( "gone.csv" ) ) )
                {
                        bannerErrorFound = true;
                }
        }
        QVERIFY( bannerErrorFound );

        // Re-picking a replacement file keeps the saved column choice and fills the rows
        const QString replacementPath = dir.filePath( QStringLiteral( "replacement.csv" ) );
        {
                QFile f( replacementPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU,Unit price\nX-9,12.34\n" ) > 0 );
        }
        QVERIFY( fill->importFile( replacementPath ) );
        QCoreApplication::processEvents();
        QCOMPARE( loaded->externalDataSource().columnMap.value( QStringLiteral( "price" ) ),
                  QStringLiteral( "Unit price" ) );
        QTRY_COMPARE_WITH_TIMEOUT( loaded->fillRows().size(), qsizetype( 1 ), 3000 );
        QCOMPARE( loaded->fillRows().first().value( QStringLiteral( "price" ) ), QStringLiteral( "12.34" ) );
}


void TestDataInDesigner::oldFormatLabelWithoutExternalSourceStillLoads()
{
        // Save a label with no ExternalDataSource (as older versions produced) and verify it loads
        QByteArray xml;
        {
                Model legacy;
                legacy.setTmplate( makeTemplate() );
                auto* text = new ModelTextObject();
                text->setText( QStringLiteral( "Hello ${name}" ) );
                legacy.addObject( text );
                XmlLabelCreator::writeBuffer( &legacy, xml );
        }
        QVERIFY( !xml.contains( "ExternalDataSource" ) );

        Model* loaded = XmlLabelParser::readBuffer( xml );
        QVERIFY( loaded != nullptr );
        QCOMPARE( loaded->externalDataSource().kind, ExternalSourceKind::None );
        QVERIFY( !loaded->externalDataSource().isValid() );
        QCOMPARE( loaded->objectList().size(), 1 );

        MainWindow win;
        win.resize( 1440, 900 );
        win.setModel( loaded );
        win.show();
        QCoreApplication::processEvents();
        QVERIFY( loaded->fillRows().isEmpty() );
        QVERIFY( loaded->sourceColumns().isEmpty() );
}


QTEST_MAIN( TestDataInDesigner )


///
/// Not a check: with GLABELS_THEME_SCREENSHOTS set, writes a screenshot of each step of the
/// data workflow so the layout can be reviewed.  Skipped otherwise.
///
void TestDataInDesigner::captureWorkflowShots()
{
        const QString shotDir = qEnvironmentVariable( "GLABELS_THEME_SCREENSHOTS" );
        if ( shotDir.isEmpty() )
        {
                QSKIP( "GLABELS_THEME_SCREENSHOTS not set" );
        }
        QDir().mkpath( shotDir );

        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* sku = new ModelTextObject();
        sku->setText( QStringLiteral( "${SKU}" ) );
        sku->setPosition( Distance::pt( 16 ), Distance::pt( 16 ) );
        sku->setSize( Distance::pt( 120 ), Distance::pt( 28 ) );
        mdl->addObject( sku );
        auto* price = new ModelTextObject();
        price->setText( QStringLiteral( "Price ${price}" ) );
        price->setPosition( Distance::pt( 16 ), Distance::pt( 56 ) );
        price->setSize( Distance::pt( 160 ), Distance::pt( 28 ) );
        mdl->addObject( price );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();
        auto save = [&]( const char* name )
        {
                QTest::qWait( 250 );
                win.grab().save( shotDir + QLatin1Char( '/' ) + QLatin1String( name ) + QStringLiteral( ".png" ) );
        };

        save( "w01-no-source" );

        mdl->setExternalDataSource( makeSheetSource() );
        save( "w02-source-no-rows" );

        QList<QMap<QString,QString>> rows;
        rows.append( { { "SKU", "A-1" }, { "Unit price", "9.99" }, { "Qty", "2" } } );
        rows.append( { { "SKU", "B-2" }, { "Unit price", "4.50" }, { "Qty", "1" } } );
        mdl->setSourceData( { "SKU", "Unit price", "Qty" }, rows );
        mdl->setFillRows( { { { "SKU", "A-1" }, { "price", "" } }, { { "SKU", "B-2" }, { "price", "" } } } );
        save( "w03-connected-needs-column" );

        mdl->selectObject( sku );
        save( "w04-object-selected" );

        mdl->unselectAll();
        mdl->setExternalDataSource( mdl->externalDataSource() );
        auto* panel = win.contentPanel();
        for ( auto* c : panel->findChildren<QCheckBox*>() )
        {
                if ( c->text() == QStringLiteral( "Show row data" ) && c->isEnabled() ) { c->setChecked( true ); }
        }
        save( "w05-show-row-data" );

        for ( auto* a : win.findChildren<QAction*>() )
        {
                if ( a->shortcut() == QKeySequence( Qt::CTRL | Qt::Key_5 ) ) { a->trigger(); break; }
        }
        save( "w06-fill-page" );
}


void TestDataInDesigner::panelTabsFollowSelectionAndMappingsCanBeChanged()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU} ${price}" ) );
        text->setPosition( Distance::pt( 10 ), Distance::pt( 10 ) );
        text->setSize( Distance::pt( 120 ), Distance::pt( 24 ) );
        mdl->addObject( text );
        mdl->setExternalDataSource( makeSheetSource() );
        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* panel = win.contentPanel();
        auto* tabs = panel->findChild<QTabBar*>();
        QVERIFY( tabs != nullptr );
        QTRY_COMPARE_WITH_TIMEOUT( tabs->currentIndex(), 1, 3000 );   // a linked source opens its columns

        QList<QMap<QString,QString>> rows;
        rows.append( { { "SKU", "A-1" }, { "Unit price", "9.99" }, { "Qty", "2" } } );
        mdl->setSourceData( { "SKU", "Unit price", "Qty" }, rows );
        mdl->setFillRows( { { { "SKU", "A-1" }, { "price", "" } } } );
        QTRY_VERIFY_WITH_TIMEOUT( tabs->tabText( 1 ).contains( QStringLiteral( "1 to map" ) ), 3000 );

        // The tab follows the selection
        mdl->selectObject( text );
        QTRY_COMPARE_WITH_TIMEOUT( tabs->currentIndex(), 0, 3000 );
        mdl->unselectAll();
        QTRY_COMPARE_WITH_TIMEOUT( tabs->currentIndex(), 1, 3000 );

        // A column activated with nothing selected becomes new text, below the existing object
        QCOMPARE( mdl->objectList().size(), 1 );
        emit panel->fieldActivated( QStringLiteral( "Unit price" ) );
        QCOMPARE( mdl->objectList().size(), 2 );
        auto* added = dynamic_cast<ModelTextObject*>( mdl->objectList().last() );
        QVERIFY( added != nullptr );
        QCOMPARE( added->text(), QStringLiteral( "${Unit price}" ) );
        QVERIFY( added->y0() > text->y0() );
        QCOMPARE( tabs->currentIndex(), 1 );   // still on the columns, ready for the next one

        // Rows and print is one click away
        QSignalSpy rowsSpy( panel, &ribbon::ContentPanel::rowsAndPrintRequested );
        QPushButton* rowsBtn = nullptr;
        for ( auto* b : panel->findChildren<QPushButton*>() )
        {
                if ( b->isVisibleTo( panel ) && b->text().startsWith( QStringLiteral( "Rows and print" ) ) ) { rowsBtn = b; }
        }
        QVERIFY( rowsBtn != nullptr );
        rowsBtn->click();
        QCOMPARE( rowsSpy.count(), 1 );

        // Map ${price}, then change it and go back to matching by name
        emit panel->columnChosen( QStringLiteral( "price" ), QStringLiteral( "Unit price" ) );
        QTRY_COMPARE_WITH_TIMEOUT( mdl->externalDataSource().columnMap.value( "price" ), QStringLiteral( "Unit price" ), 3000 );

        QToolButton* mappedToggle = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( ( mappedToggle = [&]() -> QToolButton* {
                for ( auto* b : panel->findChildren<QToolButton*>() )
                {
                        if ( b->isVisibleTo( panel ) && b->text().contains( QStringLiteral( "Fields you mapped" ) ) ) { return b; }
                }
                return nullptr; }() ) != nullptr, 3000 );
        mappedToggle->click();

        QComboBox* combo = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( ( combo = [&]() -> QComboBox* {
                for ( auto* c : panel->findChildren<QComboBox*>() )
                {
                        if ( c->isVisibleTo( panel ) && c->accessibleName() == QStringLiteral( "Column for price" ) ) { return c; }
                }
                return nullptr; }() ) != nullptr, 3000 );
        QCOMPARE( combo->currentData().toString(), QStringLiteral( "Unit price" ) );

        const int reset = combo->findData( ribbon::ContentPanel::resetColumnToken() );
        QVERIFY( reset >= 0 );
        combo->setCurrentIndex( reset );
        QMetaObject::invokeMethod( combo, "activated", Q_ARG( int, reset ) );
        QTRY_VERIFY_WITH_TIMEOUT( !mdl->externalDataSource().columnMap.contains( "price" ), 3000 );
}


void TestDataInDesigner::rowPreviewStartsOnAndSamplesFollowTheRow()
{
        MainWindow win;
        win.resize( 1440, 900 );

        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU}" ) );
        text->setPosition( Distance::pt( 10 ), Distance::pt( 10 ) );
        text->setSize( Distance::pt( 120 ), Distance::pt( 24 ) );
        mdl->addObject( text );
        mdl->setExternalDataSource( makeSheetSource() );
        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* panel = win.contentPanel();
        QList<QMap<QString,QString>> rows;
        rows.append( { { "SKU", "A-1" }, { "Unit price", "9.99" } } );
        rows.append( { { "SKU", "B-2" }, { "Unit price", "4.50" } } );
        mdl->setSourceData( { "SKU", "Unit price" }, rows );
        mdl->setFillRows( { { { "SKU", "A-1" } }, { { "SKU", "B-2" } } } );

        auto findCheck = [&]() -> QCheckBox* {
                for ( auto* c : panel->findChildren<QCheckBox*>() )
                {
                        if ( c->text() == QStringLiteral( "Show row data" ) ) { return c; }
                }
                return nullptr; };
        auto findRowLabel = [&]() -> QLabel* {
                for ( auto* l : panel->findChildren<QLabel*>() )
                {
                        if ( l->isVisibleTo( panel ) && l->text().startsWith( QStringLiteral( "Row " ) ) ) { return l; }
                }
                return nullptr; };
        auto sampleName = [&]( const QString& column ) -> QString {
                for ( auto* w : panel->findChildren<QWidget*>() )
                {
                        if ( w->isVisibleTo( panel ) && w->accessibleName().startsWith( QStringLiteral( "Column %1," ).arg( column ) ) )
                        {
                                return w->accessibleName();
                        }
                }
                return QString(); };

        // A label that already uses a column is shown with real data as soon as rows arrive
        QTRY_VERIFY_WITH_TIMEOUT( findCheck() && findCheck()->isChecked(), 3000 );
        QTRY_VERIFY_WITH_TIMEOUT( findRowLabel() && findRowLabel()->text() == QStringLiteral( "Row 1 of 2 · A-1" ), 3000 );
        QTRY_COMPARE_WITH_TIMEOUT( sampleName( "Unit price" ), QStringLiteral( "Column Unit price, sample 9.99, Not on label" ), 3000 );

        // Stepping names the row and moves the column samples with it
        QToolButton* next = nullptr;
        for ( auto* b : panel->findChildren<QToolButton*>() )
        {
                if ( b->accessibleName() == QStringLiteral( "Next row" ) ) { next = b; }
        }
        QVERIFY( next != nullptr );
        next->click();
        QTRY_VERIFY_WITH_TIMEOUT( findRowLabel() && findRowLabel()->text() == QStringLiteral( "Row 2 of 2 · B-2" ), 3000 );
        QTRY_COMPARE_WITH_TIMEOUT( sampleName( "Unit price" ), QStringLiteral( "Column Unit price, sample 4.50, Not on label" ), 3000 );

        // It can be turned off, and stays off while the rows are refreshed
        findCheck()->setChecked( false );
        mdl->setSourceData( { "SKU", "Unit price" }, rows );
        QCoreApplication::processEvents();
        QVERIFY( !findCheck()->isChecked() );
}


void TestDataInDesigner::barcodeKnowsWhetherItsDataIsValidForARow()
{
        ModelBarcodeObject barcode;
        barcode.setBcData( QStringLiteral( "${code}" ) );
        barcode.setSize( Distance::pt( 120 ), Distance::pt( 40 ) );

        merge::Record good;
        good[ QStringLiteral( "code" ) ] = QStringLiteral( "ABC123" );
        merge::Record bad;
        bad[ QStringLiteral( "code" ) ] = QStringLiteral( "ab~€|" );
        merge::Record empty;
        empty[ QStringLiteral( "code" ) ] = QString();

        QVERIFY( barcode.isDataValidFor( good, Variables() ) );
        QVERIFY( !barcode.isDataValidFor( bad, Variables() ) );
        QVERIFY( !barcode.isDataValidFor( empty, Variables() ) );
}


void TestDataInDesigner::fileImportFillsFieldsWhoseHeadersDifferInCase()
{
        // The panel lists "sku" as filling ${SKU}; the table must be filled the same way
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath = dir.filePath( QStringLiteral( "lower.csv" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "sku,unit_price,Quantity\nA-1,9.99,3\nB-2,4.50,0\n" ) > 0 );
        }

        MainWindow win;
        win.resize( 1440, 900 );
        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${SKU} ${Unit price}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 150 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* fill = win.findChild<FillView*>();
        QVERIFY( fill != nullptr );
        QVERIFY( fill->importFile( csvPath ) );
        QCoreApplication::processEvents();

        QCOMPARE( mdl->externalDataSource().kind, ExternalSourceKind::File );
        QTRY_COMPARE_WITH_TIMEOUT( mdl->fillRows().size(), qsizetype( 2 ), 3000 );
        QCOMPARE( mdl->fillRows().at( 0 ).value( QStringLiteral( "SKU" ) ), QStringLiteral( "A-1" ) );
        QCOMPARE( mdl->fillRows().at( 1 ).value( QStringLiteral( "SKU" ) ), QStringLiteral( "B-2" ) );
        QCOMPARE( mdl->fillRows().at( 0 ).value( QStringLiteral( "Unit price" ) ), QStringLiteral( "9.99" ) );

        // A file can be re-read from the Data panel and from Home > Data (a live source's banner
        // update must not switch the Home button off again)
        QTRY_VERIFY_WITH_TIMEOUT( [&]() {
                int enabledRefresh = 0;
                for ( auto* b : win.findChildren<QAbstractButton*>() )
                {
                        if ( b->text() == QStringLiteral( "Refresh" ) && b->isEnabled() ) { ++enabledRefresh; }
                }
                return enabledRefresh >= 2; }(), 3000 );
}


void TestDataInDesigner::droppingAColumnOnALoneFieldRebindsItForFileImportsToo()
{
        QTemporaryDir dir;
        QVERIFY( dir.isValid() );
        const QString csvPath = dir.filePath( QStringLiteral( "prices.csv" ) );
        {
                QFile f( csvPath );
                QVERIFY( f.open( QIODevice::WriteOnly | QIODevice::Text ) );
                QVERIFY( f.write( "SKU,Unit price\nA-1,9.99\n" ) > 0 );
        }

        MainWindow win;
        win.resize( 1440, 900 );
        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        auto* text = new ModelTextObject();
        text->setText( QStringLiteral( "${price}" ) );
        text->setPosition( Distance::pt( 20 ), Distance::pt( 20 ) );
        text->setSize( Distance::pt( 120 ), Distance::pt( 24 ) );
        mdl->addObject( text );

        win.setModel( mdl );
        win.show();
        QCoreApplication::processEvents();

        auto* fill = win.findChild<FillView*>();
        QVERIFY( fill != nullptr );
        QVERIFY( fill->importFile( csvPath ) );
        QCoreApplication::processEvents();
        QCOMPARE( mdl->externalDataSource().kind, ExternalSourceKind::File );
        QVERIFY( mdl->externalDataSource().isValid() );
        QTRY_VERIFY_WITH_TIMEOUT( !mdl->sourceColumns().isEmpty(), 3000 );

        // ${price} has no column; dropping "Unit price" on it maps it instead of adding a second token
        dropColumn( win.labelEditor(), centerOf( win.labelEditor(), text ), QStringLiteral( "Unit price" ) );
        QTRY_COMPARE_WITH_TIMEOUT( mdl->externalDataSource().columnMap.value( "price" ), QStringLiteral( "Unit price" ), 3000 );
        QCOMPARE( mdl->objectList().size(), 1 );
        // The undo snapshot restores the model object, so look the text up again
        auto* current = dynamic_cast<ModelTextObject*>( mdl->objectList().first() );
        QVERIFY( current != nullptr );
        QCOMPARE( current->text(), QStringLiteral( "${price}" ) );
}


void TestDataInDesigner::f6MovesFocusBetweenPanes()
{
        MainWindow win;
        win.resize( 1440, 900 );
        auto* mdl = new Model();
        mdl->setTmplate( makeTemplate() );
        win.setModel( mdl );
        win.show();
        QVERIFY( QTest::qWaitForWindowActive( &win ) );

        auto* editor = win.labelEditor();
        auto* panel = win.contentPanel();
        QVERIFY( editor && panel );
        panel->setVisible( true );

        editor->setFocus();
        QCoreApplication::processEvents();
        QCOMPARE( QApplication::focusWidget(), static_cast<QWidget*>( editor ) );

        // From the label, F6 goes to the Content panel; Shift+F6 comes back
        QTest::keyClick( &win, Qt::Key_F6 );
        QCoreApplication::processEvents();
        QVERIFY( QApplication::focusWidget() != nullptr );
        QVERIFY( panel->isAncestorOf( QApplication::focusWidget() ) || QApplication::focusWidget() == panel );

        QTest::keyClick( &win, Qt::Key_F6, Qt::ShiftModifier );
        QCoreApplication::processEvents();
        QCOMPARE( QApplication::focusWidget(), static_cast<QWidget*>( editor ) );
}
