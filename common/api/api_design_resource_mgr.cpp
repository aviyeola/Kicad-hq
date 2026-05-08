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

#include <fmt/format.h>
#include <project.h>
#include <api/api_design_resource_mgr.h>
#include <api/api_fmt_fp_model_path.h>
#include <kicad_curl/kicad_curl_easy.h>
#include <optional>
#include <wx/debug.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <eda_base_frame.h>
#include <api/api_design_content.h>
#include <wildcards_and_files_ext.h>
#include <wx/string.h>
#include <wx/wfstream.h>
#include <wx/log.h>
#include "api_open_project_url_impl.h"
#include "api_open_project_url_current_proc_impl.h"
#include <copilot_logger.h>

#include "kiway/reload_fp_lib.h"
#include "kiway/update_fp_model_path.h"

#include "libraries/library_manager.h"
#include "pgm_base.h"

constexpr auto kProjectResourceDirName = "kicad_api_libs";
constexpr auto kProjectPrettyName = "kicad_api_lib";
constexpr auto kProject3DModelName = "3d_models";
constexpr auto kTraceResourceIO = "API_RESOURCE_IO";


API_DESIGN_RESOURCE_MGR::API_DESIGN_RESOURCE_MGR( EDA_BASE_FRAME& aFrame ) :
        m_frame( aFrame )
{
}

API_DESIGN_RESOURCE_MGR::~API_DESIGN_RESOURCE_MGR()
{
}

std::optional<std::string> API_DESIGN_RESOURCE_MGR::DownloadURL( std::string const& aUrl )
{
    KICAD_CURL_EASY curl;
    curl.SetURL( aUrl );
    curl.Perform();

    static const auto checkServerResponse = []( auto& aCurl )
    {
        int statusCode = aCurl.GetResponseStatusCode();
        if( statusCode != 200 )
        {
            wxLogWarning( "HTTP error: %d", statusCode );
            return false;
        }

        return true;
    };

    if( !checkServerResponse( curl ) )
    {
        return {};
    }

    return std::make_optional( curl.GetBuffer() );
}

std::string API_DESIGN_RESOURCE_MGR::ExtractFileName( std::string const& aUrl )
{
    auto pos = aUrl.find_last_of( '/' );

    if( pos == std::string::npos || pos == aUrl.length() - 1 )
    {
        return {};
    }

    return aUrl.substr( pos + 1 );
}

std::string API_DESIGN_RESOURCE_MGR::ExtactFileExtension( std::string const& aUrl )
{
    auto pos = aUrl.find_last_of( '.' );

    if( pos == std::string::npos || pos == aUrl.length() - 1 )
    {
        return {};
    }

    return aUrl.substr( pos + 1 );
}

std::string API_DESIGN_RESOURCE_MGR::RemoveFileExt( std::string const& aFileName )
{
    auto pos = aFileName.find_last_of( '.' );

    if( pos == std::string::npos || pos == aFileName.length() - 1 )
    {
        return aFileName;
    }

    return aFileName.substr( 0, pos );
}

std::string API_DESIGN_RESOURCE_MGR::FormatSymbolFpPropertyValue( std::string const& aFootprintName )
{
    return fmt::format( "{}:{}", GetAPIFootprintPrettyName(), aFootprintName );
}

std::string API_DESIGN_RESOURCE_MGR::GetAPIFootprintPrettyName()
{
    return kProjectPrettyName;
}


std::string API_DESIGN_RESOURCE_MGR::GetAPIFootprintPrettyDirName()
{
    return fmt::format( "{}.{}", GetAPIFootprintPrettyName(), FILEEXT::KiCadFootprintLibPathExtension );
}

std::string API_DESIGN_RESOURCE_MGR::FormatToValidFileName( std::string const& aComponentName )
{
    static const std::string invalidChars = "\\/:*?\"<>|";
    std::string              result = aComponentName;

    for( char& c : result )
    {
        if( invalidChars.find( c ) != std::string::npos )
            c = '_';
    }

    // Optionally, trim whitespace from both ends
    size_t start = result.find_first_not_of( " \t\r\n" );
    size_t end = result.find_last_not_of( " \t\r\n" );
    if( start == std::string::npos )
        return ""; // All whitespace
    return result.substr( start, end - start + 1 );
}

wxString API_DESIGN_RESOURCE_MGR::FormatAPISymbolURI( std::string const& aSymbolName )
{
    return wxString::Format( "${KIPRJMOD}/%s/%s", kProjectResourceDirName, aSymbolName );
}


wxString API_DESIGN_RESOURCE_MGR::GetProjectResourceDirInternal( ProjectResourceDir aType ) const
{
    const auto prjDir = GetProjectDirectory();
    wxFileName resDir( prjDir );

    switch( aType )
    {
    case ProjectResourceDir::PROJECT_ROOT: break;
    case ProjectResourceDir::SYMBOL_DIR:
    {
        resDir.AppendDir( kProjectResourceDirName );
        break;
    }
    case ProjectResourceDir::PRETTY_DIR:
    {
        resDir.AppendDir( kProjectResourceDirName );
        resDir.AppendDir( GetAPIFootprintPrettyDirName() );
        break;
    }
    case ProjectResourceDir::MODEL_3D_DIR:
    {
        resDir.AppendDir( kProjectResourceDirName );
        resDir.AppendDir( kProject3DModelName );
        break;
    }

    default:
        wxASSERT_MSG( false,
                      wxString::Format( "Unknown project resource directory type: %d", static_cast<int>( aType ) ) );
        return {};
    }

    return resDir.GetFullPath();
}

bool API_DESIGN_RESOURCE_MGR::SetupProjectResourceDirs()
{
    for( int type = ProjectResourceDir::BEGIN; type < ProjectResourceDir::END; ++type )
    {
        const auto target_dir = GetProjectResourceDirInternal( static_cast<ProjectResourceDir>( type ) );

        wxFileName resDir( target_dir );

        if( !resDir.DirExists( target_dir ) )
        {
            if( !resDir.Mkdir( wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL ) )
            {
                wxLogError( wxString::Format( _( "Cannot create project resource path '%s'." ), resDir.GetPath() ) );
                return false;
            }
        }
    }

    return true;
}

wxString API_DESIGN_RESOURCE_MGR::GetProjectApiFpUri() const
{
    return wxString::Format( "${KIPRJMOD}/%s/%s", kProjectResourceDirName, GetAPIFootprintPrettyDirName() );
}

wxString API_DESIGN_RESOURCE_MGR::GetProjectDirectory() const
{
    return m_frame.Prj().GetProjectPath();
}

std::optional<wxString> API_DESIGN_RESOURCE_MGR::GetProjectResourceDir( ProjectResourceDir aType )
{
    if( !SetupProjectResourceDirs() )
    {
        wxLogError( "Failed to set up project resource directories." );
        return {};
    }

    return GetProjectResourceDirInternal( aType );
}


std::optional<wxString> API_DESIGN_RESOURCE_MGR::GetProjectResourceSavePath( ProjectResourceDir aType,
                                                                             wxString const&    aName )
{
    COPILOT_LOG_INFO( "enter GetProjectResourceSavePath, type: {}, name: {}", static_cast<int>( aType ),
                      aName.ToStdString() );
    const auto resDir = GetProjectResourceDir( aType );

    if( !resDir )
    {
        COPILOT_LOG_ERROR( "Failed to get project resource directory for type {}", static_cast<int>( aType ) );
        wxLogError( "Failed to get project resource directory." );
        return {};
    }
    COPILOT_LOG_INFO( "Got project resource directory: {}", resDir->ToStdString() );

    wxFileName savePath( *resDir );
    savePath.SetFullName( aName );
    auto fullPath = savePath.GetFullPath();
    COPILOT_LOG_INFO( "Generated save path: {}", fullPath.ToStdString() );
    return fullPath;
}

bool API_DESIGN_RESOURCE_MGR::WriteProjectResource( wxString const& aPath, std::string const& aContent )
{
    COPILOT_LOG_INFO( "enter WriteProjectResource, path: {}, content size: {} bytes", aPath.ToStdString(),
                      aContent.size() );
    try
    {
        wxFFileOutputStream fileStream( aPath, "wb" );

        if( !fileStream.IsOk() )
        {
            COPILOT_LOG_ERROR( "Failed to open file stream for writing: {}", aPath.ToStdString() );
            wxLogTrace( kTraceResourceIO, wxT( "Warning: could not save %s" ), aPath );
            return false;
        }

        if( !fileStream.WriteAll( aContent.c_str(), aContent.size() ) )
        {
            COPILOT_LOG_ERROR( "Failed to write all content to file: {}", aPath.ToStdString() );
            wxLogTrace( kTraceResourceIO, wxT( "Warning: could not save %s" ), aPath );
            return false;
        }

        fileStream.Close();
        COPILOT_LOG_INFO( "WriteProjectResource succeeded for: {}", aPath.ToStdString() );
    }
    catch( const std::exception& e )
    {
        COPILOT_LOG_ERROR( "Exception in WriteProjectResource for {}: {}", aPath.ToStdString(), e.what() );
        wxLogTrace( kTraceResourceIO, wxT( "Catch error: could not save %s. IO error %s" ), aPath, e.what() );
        return false;
    }

    return true;
}

bool API_DESIGN_RESOURCE_MGR::WriteProjectResource( ProjectResourceDir aType, wxString const& aName,
                                                    std::string const& aContent )
{
    COPILOT_LOG_INFO( "enter WriteProjectResource (with type), type: {}, name: {}, content size: {} bytes",
                      static_cast<int>( aType ), aName.ToStdString(), aContent.size() );
    if( aContent.empty() )
    {
        COPILOT_LOG_ERROR( "Content is empty, cannot write!" );
        return false;
    }

    const auto savePath = GetProjectResourceSavePath( aType, aName );

    if( !savePath )
    {
        COPILOT_LOG_ERROR( "Failed to get project resource save path!" );
        wxLogError( "Failed to get project resource save path." );
        return false;
    }

    return WriteProjectResource( *savePath, aContent );
}

wxString API_DESIGN_RESOURCE_MGR::GetKiCadLibType()
{
    return wxT( "KiCad" );
}

wxString API_DESIGN_RESOURCE_MGR::GetIPClibDesc()
{
    return wxT( "Added by KiCad IPC API" );
}


bool API_DESIGN_RESOURCE_MGR::UpdateLibTable( LIBRARY_TABLE_TYPE aLibT, const wxString& aNickname,
                                              const wxString& aURI )
{
    // For symbol , shall call do_add_library instead
    assert( aLibT != LIBRARY_TABLE_TYPE::SYMBOL );

    LIBRARY_MANAGER&              manager = Pgm().GetLibraryManager();
    std::optional<LIBRARY_TABLE*> tableOpt = manager.Table( aLibT, LIBRARY_TABLE_SCOPE::PROJECT );

    if( !tableOpt )
    {
        wxLogError( "Unable to access the library table." );
        return false;
    }

    LIBRARY_TABLE* table = *tableOpt;

    if( table->HasRow( aNickname ) )
    {
        if( std::optional<LIBRARY_TABLE_ROW*> rowOpt = table->Row( aNickname ); rowOpt )
        {
            LIBRARY_TABLE_ROW* row = *rowOpt;

            if( row->URI() != aURI )
            {
                row->SetURI( aURI );

                if( !table->Save() )
                {
                    wxLogError( "Failed to save the library table." );
                    return false;
                }
            }
        }

        return true;
    }

    LIBRARY_TABLE_ROW& row = table->InsertRow();
    row.SetNickname( aNickname );
    row.SetURI( aURI );
    row.SetType( GetKiCadLibType() );
    row.SetOptions( wxString() );
    row.SetDescription( GetIPClibDesc() );
    row.SetOk( true );

    if( !table->Save() )
    {
        wxLogError( "Failed to save the library table." );
        return false;
    }

    Pgm().GetLibraryManager().LoadProjectTables( { aLibT } );
    return true;
}

bool API_DESIGN_RESOURCE_MGR::SaveSymbolContentToProject( NAMED_CONTENT const& aContent )
{
    COPILOT_LOG_INFO( "enter SaveSymbolContentToProject, filename: {}, content size: {} bytes", aContent.filename,
                      aContent.content.size() );
    if( !WriteProjectResource( SYMBOL_DIR, aContent.filename, aContent.content ) )
    {
        COPILOT_LOG_ERROR( "Failed to save symbol {} to project", aContent.filename );
        wxLogError( "Failed to save symbol %s to project", aContent.filename );
        return false;
    }
    COPILOT_LOG_INFO( "SaveSymbolContentToProject succeeded for: {}", aContent.filename );
    return true;
}

bool API_DESIGN_RESOURCE_MGR::SaveFootprintContentToProject( NAMED_CONTENT const& aContent )
{
    COPILOT_LOG_INFO( "enter SaveFootprintContentToProject, filename: {}, content size: {} bytes", aContent.filename,
                      aContent.content.size() );
    if( !WriteProjectResource( PRETTY_DIR, aContent.filename, aContent.content ) )
    {
        COPILOT_LOG_ERROR( "Failed to save footprint {} to project", aContent.filename );
        wxLogError( "Failed to save footprint %s to project", aContent.filename );
        return false;
    }
    COPILOT_LOG_INFO( "SaveFootprintContentToProject succeeded for: {}", aContent.filename );
    return true;
}

bool API_DESIGN_RESOURCE_MGR::Save3dModelToProject( NAMED_CONTENT const&           aContent,
                                                    std::optional<wxString> const& aFootprintPath )
{
    const auto model_name = aContent.filename;

    if( !WriteProjectResource( MODEL_3D_DIR, aContent.filename, aContent.content ) )
    {
        wxLogError( "Failed to save 3d model %s to project", aContent.filename );
        return false;
    }

    if( aFootprintPath )
    {
        UpdateFpModelPath( m_frame.Kiway(), *aFootprintPath, FormatFootprintModelPath( model_name ) );
    }

    return true;
}

std::optional<COMPONENT_CONTENT> API_DESIGN_RESOURCE_MGR::GetComponentConent( COMPONENT_RESOURCE const& aResource )
{
    COPILOT_LOG_INFO( "enter GetComponentConent" );
    const auto& symbol_uri = aResource.symbol_resource.uri;
    COPILOT_LOG_INFO( "Downloading symbol from URI: {}", symbol_uri );
    const auto symbol_content = API_DESIGN_RESOURCE_MGR::DownloadURL( symbol_uri );

    if( !symbol_content )
    {
        COPILOT_LOG_ERROR( "Failed to download symbol from {}", symbol_uri );
        wxLogWarning( "Failed to download symbol from %s", symbol_uri );
        return {};
    }
    COPILOT_LOG_INFO( "Symbol downloaded successfully, size: {} bytes", symbol_content->size() );


    const auto symbol_name = API_DESIGN_RESOURCE_MGR::FormatToValidFileName(
            aResource.component_name ? *aResource.component_name
                                     : API_DESIGN_RESOURCE_MGR::ExtractFileName( symbol_uri ) );
    COPILOT_LOG_INFO( "Using symbol name: {}", symbol_name );

    const auto symbol_filename =
            fmt::format( "{}.{}", symbol_name, API_DESIGN_RESOURCE_MGR::ExtactFileExtension( symbol_uri ) );
    COPILOT_LOG_INFO( "Symbol filename: {}", symbol_filename );

    COMPONENT_CONTENT component_content{ symbol_filename, *symbol_content };
    for( const auto& attr : aResource.attributes )
    {
        COPILOT_LOG_DEBUG( "Adding attribute: {} = {}", attr.name, attr.value );
        component_content.attributes.push_back( { attr.name, attr.value } );
    }
    COPILOT_LOG_INFO( "Added {} attributes", component_content.attributes.size() );

    COPILOT_LOG_INFO( "Processing {} footprint resources", aResource.footprint_resources.size() );
    for( const auto& fp : aResource.footprint_resources )
    {
        if( !fp.uri || fp.uri->empty() )
        {
            COPILOT_LOG_DEBUG( "Skipping footprint resource with empty URI" );
            continue;
        }

        FOOTPRINT_CONENT footprint_resource;
        const auto       fp_uri = *fp.uri;
        COPILOT_LOG_INFO( "Downloading footprint from URI: {}", fp_uri );
        const auto fp_content = API_DESIGN_RESOURCE_MGR::DownloadURL( fp_uri );

        if( !fp_content )
        {
            COPILOT_LOG_ERROR( "Failed to download footprint from {}", fp_uri );
            wxLogWarning( "Failed to download footprint from %s", fp_uri );
            continue;
        }
        COPILOT_LOG_INFO( "Footprint downloaded successfully, size: {} bytes", fp_content->size() );

        // NOTE : The footprint name from eda.cn maybe messy, while the symbol name is always the MPN, so we use the symbol name as footprint name.
        const auto ensure_name_is_meaningful = [&]( const auto& aUri )
        {
            return component_content.footprints.empty()
                           ? fmt::format( "{}.{}", symbol_name, API_DESIGN_RESOURCE_MGR::ExtactFileExtension( aUri ) )
                           : API_DESIGN_RESOURCE_MGR::ExtractFileName( aUri );
        };


        footprint_resource.footprint.filename = ensure_name_is_meaningful( fp_uri );
        COPILOT_LOG_INFO( "Footprint filename: {}", footprint_resource.footprint.filename );
        footprint_resource.footprint.content = *fp_content;

        COPILOT_LOG_INFO( "Processing {} 3D models for footprint", fp.models.size() );
        for( const auto& ml : fp.models )
        {
            NAMED_CONTENT model;

            const auto model_uri = ml.uri;
            COPILOT_LOG_INFO( "Downloading 3D model from URI: {}", model_uri );
            const auto model_content = API_DESIGN_RESOURCE_MGR::DownloadURL( model_uri );

            if( !model_content )
            {
                COPILOT_LOG_ERROR( "Failed to download 3D model from {}", model_uri );
                wxLogWarning( "Failed to download 3D model from %s", model_uri );
                continue;
            }
            COPILOT_LOG_INFO( "3D model downloaded successfully, size: {} bytes", model_content->size() );

            model.filename = ensure_name_is_meaningful( model_uri );
            COPILOT_LOG_INFO( "3D model filename: {}", model.filename );
            model.content = *model_content;
            footprint_resource.models.push_back( model );
        }
        COPILOT_LOG_INFO( "Added {} 3D models for this footprint", footprint_resource.models.size() );

        component_content.footprints.push_back( std::move( footprint_resource ) );
    }
    COPILOT_LOG_INFO( "GetComponentConent completed successfully, added {} footprints",
                      component_content.footprints.size() );

    return component_content;
}

bool API_DESIGN_RESOURCE_MGR::ReloadFootprintLib( const wxString& aNickName )
{
    return ::ReloadFootprintLib( m_frame.Kiway(), &m_frame.Prj(), aNickName );
}
