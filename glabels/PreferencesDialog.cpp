//  PreferencesDialog.cpp
//
//  Copyright (C) 2016-2026  Jaye Evins <evins@snaught.com>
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


#include "PreferencesDialog.hpp"

#include "AppearanceModel.hpp"
#include "UpdateUi.hpp"

#include "model/Settings.hpp"
#include "theme/Theme.hpp"
#include "theme/ThemeScheme.hpp"

#include <QTabBar>
#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QGroupBox>
#include <QLabel>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QStandardPaths>


namespace glabels
{

        ///
        /// Constructor
        ///
        PreferencesDialog::PreferencesDialog( QWidget *parent )
                : QDialog(parent)
        {
                setupUi( this );
                buttonBox->setContentsMargins( 0, 18, 0, 0 );


                auto units = model::Settings::units();

                switch ( units.toEnum() )
                {
                case model::Units::IN:
                        unitsInchesRadio->setChecked( true );
                        break;
                case model::Units::MM:
                        unitsMillimetersRadio->setChecked( true );
                        break;
                case model::Units::CM:
                        unitsCentimetersRadio->setChecked( true );
                        break;
                case model::Units::PC:
                        unitsPicasRadio->setChecked( true );
                        break;
                default:
                        unitsPointsRadio->setChecked( true );
                        break;
                }


                switch ( model::Settings::gridOrigin() )
                {
                case model::Settings::ORIGIN_CENTER:
                        gridOriginCenterRadio->setChecked( true );
                        break;
                case model::Settings::ORIGIN_TL:
                        gridOriginTlRadio->setChecked( true );
                        break;
                default:
                        gridOriginTlRadio->setChecked( true );
                        break;
                }


                auto gridSpacing = model::Settings::gridSpacing();

                gridSpacingSpin->setDecimals( units.resolutionDigits() );
                gridSpacingSpin->setSingleStep( units.resolution() );
                gridSpacingSpin->setMinimum( units.resolution() );
                gridSpacingSpin->setSuffix( " " + units.toIdString() );
                gridSpacingSpin->setValue( gridSpacing.inUnits( units ) );


                appearanceSystemRadio->setVisible( AppearanceModel::supportsSystemColorScheme() );


                switch ( model::Settings::colorScheme() )
                {
                case model::Settings::LIGHT_COLOR_SCHEME:
                        appearanceLightRadio->setChecked( true );
                        break;
                case model::Settings::DARK_COLOR_SCHEME:
                        appearanceDarkRadio->setChecked( true );
                        break;
#if QT_VERSION >= QT_VERSION_CHECK(6,8,0)
                case model::Settings::SYSTEM_COLOR_SCHEME:
                        appearanceSystemRadio->setChecked( true );
                        break;
#endif
                default:
                        appearanceLightRadio->setChecked( true );
                        break;
                }

                switch ( model::Settings::iconStyle() )
                {
                case model::Settings::FLAT_ICON_STYLE:
                        appearanceIconFlatRadio->setChecked( true );
                        break;
                case model::Settings::VECTOR_ICON_STYLE:
                        appearanceIconVectorRadio->setChecked( true );
                        break;
                default:
                        appearanceIconFlatRadio->setChecked( true );
                        break;
                }


                auto path = model::Settings::startupPath();
                if ( path.isEmpty() )
                {
                        startupParentRadio->setChecked( true );
                }
                else if ( path == QStandardPaths::writableLocation( QStandardPaths::HomeLocation ) )
                {
                        startupHomeRadio->setChecked( true );
                }
                else if ( path == QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation ) )
                {
                        startupDocumentsRadio->setChecked( true );
                }
                else
                {
                        startupOtherRadio->setChecked( true );
                }

                if ( path.isEmpty() )
                {
                        // Start with ${HOME} when browsing for user-defined startup location
                        startupOtherLineEdit->setText( QStandardPaths::writableLocation( QStandardPaths::HomeLocation ) );
                }
                else
                {
                        // Otherwise, start from previously set startup path
                        startupOtherLineEdit->setText( path );
                }


                addThemePicker();

                tabWidget->addTab( new UpdatePreferencesPage( tabWidget ), tr("Updates") );

                addAdvancedPage();

                // Every tab name is readable at once: no scroll arrows, and the dialog is at least as wide as
                // its tab strip needs
                tabWidget->tabBar()->setUsesScrollButtons( false );
                const int tabsWidth = tabWidget->tabBar()->sizeHint().width() + 48;
                if ( minimumWidth() < tabsWidth )
                {
                        setMinimumWidth( tabsWidth );
                }
                if ( width() < tabsWidth )
                {
                        resize( tabsWidth, height() );
                }

                connect( model::Settings::instance(), SIGNAL(changed()),
                         this, SLOT(onSettingsChanged()) );
        }


        ///
        /// Advanced tab: experimental features, off by default.  Applied live (the Deploy tab
        /// appears or disappears in every open window).
        ///
        void PreferencesDialog::addAdvancedPage()
        {
                auto* page = new QWidget( tabWidget );
                auto* pageLayout = new QVBoxLayout( page );

                auto* group = new QGroupBox( tr( "Experimental features" ), page );
                group->setObjectName( QStringLiteral( "advancedExperimentalGroup" ) );
                group->setProperty( "role", QStringLiteral( "card" ) );
                auto* layout = new QVBoxLayout( group );

                auto* deployCheck = new QCheckBox( tr( "Enable Deploy (experimental)" ), group );
                deployCheck->setObjectName( QStringLiteral( "enableDeployCheck" ) );
                deployCheck->setToolTip( tr( "Show the Deploy tab, which builds a single-file kiosk program from a label." ) );
                deployCheck->setChecked( model::Settings::enableDeploy() );
                layout->addWidget( deployCheck );

                pageLayout->addWidget( group );
                pageLayout->addStretch( 1 );
                tabWidget->addTab( page, tr( "Advanced" ) );

                connect( deployCheck, &QCheckBox::toggled, this, []( bool on )
                {
                        if ( on != model::Settings::enableDeploy() )
                        {
                                model::Settings::setEnableDeploy( on );
                        }
                } );
        }


        ///
        /// Theme picker (Appearance tab): the colour scheme, applied live (docs/ribbon-ui/THEMES.md)
        ///
        void PreferencesDialog::addThemePicker()
        {
                auto* group = new QGroupBox( tr( "Theme" ) );
                group->setObjectName( QStringLiteral( "appearanceThemeGroup" ) );
                auto* layout = new QVBoxLayout( group );

                auto* combo = new QComboBox( group );
                combo->setObjectName( QStringLiteral( "appearanceThemeCombo" ) );
                combo->setAccessibleName( tr( "Theme" ) );
                auto* description = new QLabel( group );
                description->setProperty( "role", QStringLiteral( "caption" ) );
                description->setWordWrap( true );
                layout->addWidget( combo );
                layout->addWidget( description );

                auto refresh = [combo, description]()
                {
                        theme::ThemeSchemes::fillCombo( combo, model::Settings::themeScheme(),
                                                        theme::Theme::instance().mode() );
                        description->setText( theme::ThemeSchemes::find( model::Settings::themeScheme() ).displayDescription() );
                };
                refresh();

                connect( combo, &QComboBox::currentIndexChanged, this, [combo]( int index )
                {
                        const QString id = combo->itemData( index ).toString();
                        if ( !id.isEmpty() && id != model::Settings::themeScheme() )
                        {
                                model::Settings::setThemeScheme( id );   // applied live by AppearanceModel
                        }
                } );
                // Follows the View tab and re-draws the swatches for Light / Dark.
                connect( &theme::Theme::instance(), &theme::Theme::changed, combo, refresh );

                // Below the Icon style card, above the spacer of the Appearance tab.
                if ( auto* tabLayout = qobject_cast<QVBoxLayout*>( groupBox_5->parentWidget()->layout() ) )
                {
                        tabLayout->insertWidget( tabLayout->indexOf( groupBox_5 ) + 1, group );
                }
        }


        ///
        /// Units Radios Changed
        ///
        void PreferencesDialog::onUnitsRadiosChanged()
        {
                if ( unitsInchesRadio->isChecked() )
                {
                        model::Settings::setUnits( model::Units::in() );
                }
                else if ( unitsMillimetersRadio->isChecked() )
                {
                        model::Settings::setUnits( model::Units::mm() );
                }
                else if ( unitsCentimetersRadio->isChecked() )
                {
                        model::Settings::setUnits( model::Units::cm() );
                }
                else if ( unitsPicasRadio->isChecked() )
                {
                        model::Settings::setUnits( model::Units::pc() );
                }
                else
                {
                        model::Settings::setUnits( model::Units::pt() );
                }
        }


        ///
        /// Grid Origin Radios Changed
        ///
        void PreferencesDialog::onGridOriginRadiosChanged()
        {
                if ( gridOriginTlRadio->isChecked() )
                {
                        model::Settings::setGridOrigin( model::Settings::ORIGIN_TL );
                }
                else if ( gridOriginCenterRadio->isChecked() )
                {
                        model::Settings::setGridOrigin( model::Settings::ORIGIN_CENTER );
                }
        }


        ///
        /// Grid Spacing Spin Changed
        ///
        void PreferencesDialog::onGridSpacingSpinChanged()
        {
                auto units = model::Settings::units();

                auto spacing = model::Distance( gridSpacingSpin->value(), units );

                model::Settings::setGridSpacing( spacing );
        }


        ///
        /// Grid Spacing Reset Button Clicked
        ///
        void PreferencesDialog::onGridSpacingResetButtonClicked()
        {
                model::Settings::resetGridSpacing();
        }


        ///
        /// Appearance Mode Radios Changed
        ///
        void PreferencesDialog::onAppearanceModeRadiosChanged()
        {
                // Color scheme
                if ( appearanceLightRadio->isChecked() )
                {
                        model::Settings::setColorScheme( model::Settings::LIGHT_COLOR_SCHEME );
                }
                else if ( appearanceDarkRadio->isChecked() )
                {
                        model::Settings::setColorScheme( model::Settings::DARK_COLOR_SCHEME );
                }
#if QT_VERSION >= QT_VERSION_CHECK(6,8,0)
                else if ( appearanceSystemRadio->isChecked() )
                {
                        model::Settings::setColorScheme( model::Settings::SYSTEM_COLOR_SCHEME );
                }
#endif
                // Icon style
                if ( appearanceIconFlatRadio->isChecked() )
                {
                        model::Settings::setIconStyle( model::Settings::FLAT_ICON_STYLE );
                }
                else if ( appearanceIconVectorRadio->isChecked() )
                {
                        model::Settings::setIconStyle( model::Settings::VECTOR_ICON_STYLE );
                }
        }


        ///
        /// Startup Location Radios Changed
        ///
        void PreferencesDialog::onStartupLocationRadiosChanged()
        {
                QString path;

                if ( startupParentRadio->isChecked() )
                {
                        path = "";
                }
                else if ( startupHomeRadio->isChecked() )
                {
                        path = QStandardPaths::writableLocation( QStandardPaths::HomeLocation );
                }
                else if ( startupDocumentsRadio->isChecked() )
                {
                        path = QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation );
                }
                else if ( startupOtherRadio->isChecked() )
                {
                        path = startupOtherLineEdit->text();
                }
                else
                {
                        qWarning() << "No startup location selected.  Should not happen!";
                        return;
                }

                model::Settings::setStartupPath( path );
                if ( !path.isEmpty() )
                {
                        QDir::setCurrent( path );
                }
        }


        ///
        /// Startup Location Radios Changed
        ///
        void PreferencesDialog::onStartupOtherBrowseButtonClicked()
        {
                auto path = QFileDialog::getExistingDirectory( this,
                                                               tr("Select startup directory"),
                                                               startupOtherLineEdit->text(),
                                                               QFileDialog::ShowDirsOnly );
                if ( !path.isEmpty() )
                {
                        startupOtherLineEdit->setText( path );
                        model::Settings::setStartupPath( path );
                        QDir::setCurrent( path );
                }
        }


        ///
        /// Settings Changed
        ///
        void PreferencesDialog::onSettingsChanged()
        {
                auto units = model::Settings::units();
                auto gridSpacing = model::Settings::gridSpacing();

                gridSpacingSpin->blockSignals( true );
                gridSpacingSpin->setDecimals( units.resolutionDigits() );
                gridSpacingSpin->setSingleStep( units.resolution() );
                gridSpacingSpin->setMinimum( units.resolution() );
                gridSpacingSpin->setSuffix( " " + units.toIdString() );
                gridSpacingSpin->setValue( gridSpacing.inUnits( units ) );
                gridSpacingSpin->blockSignals( false );
        }


} // namespace glabels
