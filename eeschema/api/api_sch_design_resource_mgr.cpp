/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright (C) 2025 Ethan Chien <liangtie.qian@gmail.com>
 * Copyright (C) 2025 KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, you may find one here:
 * http://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 * or you may search the http://www.gnu.org website for the version 2 license,
 * or you may write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA
 */


#include <memory>
#include <sch_base_frame.h>
#include <sch_io/sch_io.h>
#include <template_fieldnames.h>
#include <libraries/symbol_library_adapter.h>
#include <api/api_fmt_fp_model_path.h>
#include <api/component_field_name.h>
#include <lib_symbol.h>
#include <sch_field.h>
#include <api/api_design_content.h>
#include <string>
#include <eda_base_frame.h>
#include <project_sch.h>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <symbol_library_manager.h>
#include <copilot_logger.h>
#include "api_sch_design_resource_mgr.h"
#include "api/api_design_resource_mgr.h"
#include "kiway.h"
#include "lib_id.h"
#include "mail_type.h"
#include "symbol_library_manager.h"


class FIELD_WRITER
{
    LIB_SYMBOL*             m_lib;
    std::vector<SCH_FIELD>& m_fields;

public:
    FIELD_WRITER( LIB_SYMBOL* aLibSym, std::vector<SCH_FIELD>& aFields ) :
            m_lib( aLibSym ),
            m_fields( aFields )
    {
    }

    auto add_field( SCH_FIELD&& field, const wxString& aText )
    {
        field.SetShowInChooser( false );
        field.SetVisible( false );
        field.SetText( aText );
        m_fields.push_back( std::move( field ) );
    }

    auto add_field( const SCH_FIELD& other, const wxString& aText ) { add_field( SCH_FIELD( other ), aText ); }

    auto add_field( const std::string& aName, const std::string& aText )
    {
        add_field( SCH_FIELD( m_lib, {}, aName ), aText );
    };
};


API_SCH_DESIGN_RESOURCE_MGR::API_SCH_DESIGN_RESOURCE_MGR( EDA_BASE_FRAME& aFrame ) :
        API_DESIGN_RESOURCE_MGR( aFrame ),
        m_schIo( std::unique_ptr<SCH_IO>( SCH_IO_MGR::FindPlugin( SCH_IO_MGR::SCH_KICAD ) ) ),
        m_libMgr( new SYMBOL_LIBRARY_MANAGER( static_cast<SCH_BASE_FRAME&>( aFrame ) ) )
{
    assert( m_schIo );
}

API_SCH_DESIGN_RESOURCE_MGR::~API_SCH_DESIGN_RESOURCE_MGR()
{
}


LIB_SYMBOL* API_SCH_DESIGN_RESOURCE_MGR::SaveComponentToProject( COMPONENT_CONTENT const& aComponent )
{
    COPILOT_LOG_INFO( "enter SaveComponentToProject" );
    const auto symbol_file_name = aComponent.symbol.filename;
    COPILOT_LOG_INFO( "Symbol file name: {}", symbol_file_name );

    COPILOT_LOG_INFO( "Calling SaveSymbolContentToProject..." );
    if( !SaveSymbolContentToProject( aComponent.symbol ) )
    {
        COPILOT_LOG_ERROR( "SaveSymbolContentToProject failed!" );
        return {};
    }
    COPILOT_LOG_INFO( "SaveSymbolContentToProject succeeded!" );

    COPILOT_LOG_INFO( "Processing {} footprints...", aComponent.footprints.size() );
    for( const auto& fpc : aComponent.footprints )
    {
        COPILOT_LOG_INFO( "Saving footprint: {}", fpc.footprint.filename );
        if( !SaveFootprintContentToProject( fpc.footprint ) )
        {
            COPILOT_LOG_ERROR( "Failed to save footprint {} to project", fpc.footprint.filename );
            wxLogError( "Failed to save footprint %s to project", fpc.footprint.filename );
            continue;
        }

        const auto fp_path = *GetProjectResourceSavePath( PRETTY_DIR, fpc.footprint.filename );
        COPILOT_LOG_INFO( "Processing {} 3D models for footprint...", fpc.models.size() );
        for( const auto& model : fpc.models )
        {
            COPILOT_LOG_INFO( "Saving 3D model: {}", model.filename );
            Save3dModelToProject( model, fp_path );
        }
    }


    const auto symbol_nick_name = RemoveFileExt( symbol_file_name );
    COPILOT_LOG_INFO( "Symbol nick name: {}", symbol_nick_name );
    const auto do_AddLibrary = [this]( wxString aLibFile, LIB_ID id ) -> LIB_SYMBOL*
    {
        wxFileName fn = wxFileName( aLibFile );
        wxString   libName = fn.GetName();

        if( libName.IsEmpty() )
        {
            COPILOT_LOG_ERROR( "Library name is empty!" );
            return {};
        }

        LIBRARY_MANAGER&        manager = Pgm().GetLibraryManager();
        SYMBOL_LIBRARY_ADAPTER* adapter = PROJECT_SCH::SymbolLibAdapter( &m_frame.Prj() );


        auto lib_name = wxFileName( aLibFile ).GetName();

        COPILOT_LOG_INFO( "Calling m_libMgr->AddLibrary..." );
        if( !m_libMgr->AddLibrary( fn.GetFullPath(), LIBRARY_TABLE_SCOPE::PROJECT ) )
        {
            COPILOT_LOG_ERROR( "m_libMgr->AddLibrary failed!" );
            return {};
        }
        COPILOT_LOG_INFO( "m_libMgr->AddLibrary succeeded!" );

        std::optional<LIBRARY_TABLE*> optTable =
                manager.Table( LIBRARY_TABLE_TYPE::SYMBOL, LIBRARY_TABLE_SCOPE::PROJECT );
        wxCHECK( optTable.has_value(), nullptr );
        LIBRARY_TABLE* table = optTable.value();
        bool           success = true;

        COPILOT_LOG_INFO( "Saving library table..." );
        table->Save().map_error(
                [&]( const LIBRARY_ERROR& aError )
                {
                    COPILOT_LOG_ERROR( "Library table save error: {}", aError.message.ToStdString() );
                    wxLogError( aError.message );
                    success = false;
                } );

        if( !success )
        {
            COPILOT_LOG_ERROR( "Library table save failed!" );
            return {};
        }
        COPILOT_LOG_INFO( "Library table saved successfully!" );

        // FIXME The newly loaded symbol will make the LIB_DATA of existing ones @LIBRARY_MANAGER_ADAPTER::m_libraries messy, so we reload all the project libraries
        COPILOT_LOG_INFO( "Reloading project libraries..." );
        adapter->ProjectChanged();
        adapter->AsyncLoad();
        adapter->BlockUntilLoaded();

        std::string payload = "";
        auto        aKiway = &m_frame.Kiway();
        COPILOT_LOG_INFO( "Sending MAIL_RELOAD_LIB messages..." );
        aKiway->ExpressMail( FRAME_SCH, MAIL_RELOAD_LIB, payload, nullptr, true );
        aKiway->ExpressMail( FRAME_SCH_SYMBOL_EDITOR, MAIL_RELOAD_LIB, payload, nullptr, true );
        aKiway->ExpressMail( FRAME_SCH_VIEWER, MAIL_RELOAD_LIB, payload, nullptr, true );

        COPILOT_LOG_INFO( "Loading symbol from adapter..." );
        auto loaded_sym = adapter->LoadSymbol( id );
        if( loaded_sym )
        {
            COPILOT_LOG_INFO( "Symbol loaded successfully: {}", id.Format().wx_str().ToStdString() );
        }
        else
        {
            COPILOT_LOG_ERROR( "Failed to load symbol!" );
        }
        return loaded_sym;
    };


    const auto full_symbol_file_path = *GetProjectResourceSavePath( SYMBOL_DIR, symbol_file_name );
    COPILOT_LOG_INFO( "Full symbol file path: {}", full_symbol_file_path.ToStdString() );
    // NOTE : Do not write symbol lib table, it will crash the symbol chooser
    const auto footprint_name =
            RemoveFileExt( aComponent.footprints.size() ? aComponent.footprints.front().footprint.filename
                                                        : aComponent.symbol.filename );
    COPILOT_LOG_INFO( "Calling WriteSymbolFields with footprint name: {}", footprint_name );
    auto lib_id = WriteSymbolFields( symbol_file_name, full_symbol_file_path, symbol_nick_name, aComponent.attributes,
                                     footprint_name );

    if( !lib_id )
    {
        COPILOT_LOG_ERROR( "WriteSymbolFields failed!" );
        return {};
    }

    // TODO check if the symbol exists earlier
    COPILOT_LOG_INFO( "Checking for existing symbol..." );
    auto        existing_sym = PROJECT_SCH::SymbolLibAdapter( &m_frame.Prj() )->LoadSymbol( *lib_id );
    LIB_SYMBOL* lib_sym = nullptr;
    if( existing_sym )
    {
        COPILOT_LOG_INFO( "Found existing symbol!" );
        lib_sym = existing_sym;
    }
    else
    {
        COPILOT_LOG_INFO( "No existing symbol found, calling do_AddLibrary..." );
        lib_sym = do_AddLibrary( full_symbol_file_path, *lib_id );
    }

    if( !lib_sym )
    {
        COPILOT_LOG_ERROR( "Failed to get lib symbol (neither existing nor from do_AddLibrary)!" );
        return {};
    }

    COPILOT_LOG_INFO( "Calling UpdateLibTable for footprint..." );
    if( !UpdateLibTable( LIBRARY_TABLE_TYPE::FOOTPRINT, GetAPIFootprintPrettyName(), GetProjectApiFpUri() ) )
    {
        COPILOT_LOG_WARN( "Failed to update fp library table for {}", symbol_nick_name );
        wxLogWarning( "Failed to update fp library table for %s", symbol_nick_name );
    }
    else
    {
        COPILOT_LOG_INFO( "UpdateLibTable succeeded!" );
    }

    COPILOT_LOG_INFO( "Calling ReloadFootprintLib..." );
    if( !ReloadFootprintLib( GetAPIFootprintPrettyName() ) )
    {
        COPILOT_LOG_WARN( "Failed to reload fp library for {}", symbol_nick_name );
        wxLogWarning( "Failed to reload fp library for %s", symbol_nick_name );
    }
    else
    {
        COPILOT_LOG_INFO( "ReloadFootprintLib succeeded!" );
    }

    COPILOT_LOG_INFO( "SaveComponentToProject completed successfully!" );
    return lib_sym;
}

bool API_SCH_DESIGN_RESOURCE_MGR::SaveDesignBlockToProject( DESIGN_BLOCK_CONTENT const& aBlock )
{
    for( const auto& component : aBlock.components )
    {
        SaveComponentToProject( component );
    }

    for( const auto [schematic_file_name, schematic_content] : aBlock.schematics )
    {
        if( !WriteProjectResource( PROJECT_ROOT, schematic_file_name, schematic_content ) )
        {
            wxLogError( "Failed to save schematic %s to project", schematic_file_name );
            return {};
        }
    }

    if( aBlock.pcb )
    {
        if( !WriteProjectResource( PROJECT_ROOT, aBlock.pcb->pcb.filename, aBlock.pcb->pcb.content ) )
        {
            wxLogError( "Failed to save pcb %s to project", aBlock.pcb->pcb.filename );
            return {};
        }
    }

    return true;
}

std::optional<LIB_ID> API_SCH_DESIGN_RESOURCE_MGR::WriteSymbolFields( wxString const& aFileName,
                                                                      wxString const& aFilePath,
                                                                      wxString const& aNickName, auto const& aFields,
                                                                      auto const& aFootprintName )
{
    COPILOT_LOG_INFO( "enter WriteSymbolFields" );
    COPILOT_LOG_INFO( "FileName: {}, FilePath: {}, NickName: {}, FootprintName: {}", aFileName.ToStdString(),
                      aFilePath.ToStdString(), aNickName.ToStdString(), aFootprintName );
    LIB_SYMBOL* lib_sym{};

    auto full_fp = ( wxFileName( *GetProjectResourceSavePath( SYMBOL_DIR, aFileName ) ) ).GetFullPath();
    COPILOT_LOG_INFO( "Full symbol file path: {}", full_fp.ToStdString() );


    try
    {
        COPILOT_LOG_INFO( "Calling m_schIo->EnumerateSymbolLib..." );
        std::vector<LIB_SYMBOL*> symbols;
        m_schIo->EnumerateSymbolLib( symbols, full_fp );

        if( symbols.empty() )
        {
            COPILOT_LOG_ERROR( "Symbol '{}' not found in library table.", aNickName.ToStdString() );
            wxLogError( "Symbol '%s' not found in library table.", aNickName );
            return {};
        }

        lib_sym = symbols.front();
        COPILOT_LOG_INFO( "Found symbol: {}", lib_sym->GetName().ToStdString() );
    }
    catch( const IO_ERROR& ioe )
    {
        COPILOT_LOG_ERROR( "IO_ERROR loading symbol library '{}': {}", aNickName.ToStdString(),
                           ioe.What().ToStdString() );
        wxLogError( _( "Error loading symbol library '%s'." ) + wxS( "\n%s" ), aNickName, ioe.What() );
        return {};
    }

    LIB_ID id;
    id.SetLibNickname( aNickName );
    id.SetLibItemName( lib_sym->GetName() );
    lib_sym->SetLibId( id );

    std::map<std::string, std::string> attrs;

    COPILOT_LOG_INFO( "Processing {} fields...", aFields.size() );
    for( auto& [name, text] : aFields )
    {
        attrs.try_emplace( name, text );
    }

    std::vector<SCH_FIELD> fields;

    // FIXME : Deleting the new SCH_FIELD will crash the program
    if( attrs.find( kMPN ) != attrs.end() )
    {
        SCH_FIELD* field = new SCH_FIELD( lib_sym, FIELD_T::USER, kMPN );
        field->SetText( attrs[kMPN] );
        fields.push_back( *field );
    }

    if( attrs.find( kMANUFACTURER ) != attrs.end() )
    {
        SCH_FIELD* field = new SCH_FIELD( lib_sym, FIELD_T::USER, kMANUFACTURER );
        field->SetText( attrs[kMANUFACTURER] );
        fields.push_back( *field );
    }

    for( auto& [name, text] : attrs )
    {
        SCH_FIELD* field = nullptr;

        if( name == kVALUE )
        {
            field = new SCH_FIELD( lib_sym->GetValueField() );
        }
        else if( name == kFOOTPRINT )
        {
            continue;
        }
        else if( name == kDATASHEET )
        {
            field = new SCH_FIELD( lib_sym->GetDatasheetField() );
        }
        else if( name == kDESCRIPTION )
        {
            field = new SCH_FIELD( lib_sym->GetDescriptionField() );
        }
        else if( name != kMANUFACTURER && name != kMPN )
        {
            field = new SCH_FIELD( lib_sym, FIELD_T::USER, name );
        }
        if( name != kMANUFACTURER && name != kMPN )
        {
            field->SetText( text );
            fields.push_back( *field );
        }
    }

    SCH_FIELD* ref_field = new SCH_FIELD( lib_sym->GetReferenceField() );
    fields.push_back( *ref_field );
    const auto fp_property_value = FormatSymbolFpPropertyValue( aFootprintName );
    COPILOT_LOG_INFO( "Setting footprint field: {}", fp_property_value );
    lib_sym->GetFootprintField().SetText( fp_property_value );
    fields.push_back( lib_sym->GetFootprintField() );

    for( auto& field : fields )
    {
        const auto is_value_ref = field.GetId() == FIELD_T::REFERENCE || field.GetId() == FIELD_T::VALUE;
        field.SetVisible( is_value_ref );
        field.SetShowInChooser( is_value_ref );
    }


    COPILOT_LOG_INFO( "Calling lib_sym->SetHqPartsFields..." );
    lib_sym->SetHqPartsFields( fields );


    try
    {
        COPILOT_LOG_INFO( "Calling m_schIo->SaveSymbol to {}...", aFilePath.ToStdString() );
        // FIXME: Need to call Duplicate here
        m_schIo->SaveSymbol( aFilePath, lib_sym->Duplicate() );
        COPILOT_LOG_INFO( "SaveSymbol succeeded!" );
    }
    catch( const IO_ERROR& ioe )
    {
        COPILOT_LOG_ERROR( "IO_ERROR saving library to {}: {}", aFilePath.ToStdString(), ioe.What().ToStdString() );
        return {};
    }

    COPILOT_LOG_INFO( "WriteSymbolFields completed successfully!" );
    return id;
}
