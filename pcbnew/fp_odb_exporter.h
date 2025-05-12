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

#ifndef FP_ODB_EXPORTER_H
#define FP_ODB_EXPORTER_H

#include "fp_odb_exporter_header.h"
#include "fp_odb_exporter_template.h"
#include <filesystem>
#include <string>


class FP_ODB_EXPORTER
{
    std::string _fp_file_name;
    std::string _tmp_dir;
    std::string _project_fp;
    std::string _board_fp;
    std::string _odb_out_dir;

public:
    auto get_project_file_path() const { return _project_fp; }

    auto get_project_dir() const { return _tmp_dir; }


    auto get_board_path() const { return _board_fp; }


    auto get_odb_out_dir() const { return _odb_out_dir; }


    auto get_fp_file_name_without_suffix() const { return _fp_file_name; }

    static auto write_content_to_file( std::string const& content, std::string const& file_path )
    {
        std::ofstream file( file_path );
        file << content;
        file.close();
    }

    inline auto fmt_tmp_file_name( std::string const& file_name ) -> std::string
    {
        return ( _tmp_dir + std::filesystem::path::preferred_separator + file_name ).ToStdString();
    }


    FP_ODB_EXPORTER( std::wstring const& footprint_file_path ) :
            _fp_file_name( std::filesystem::path( footprint_file_path ).filename().string() ),
            _tmp_dir( std::filesystem::temp_directory_path().string()
                      + std::filesystem::path::preferred_separator + "fp_odb_exporter_"
                      + std::to_string( std::time( nullptr ) ) ),
            _project_fp( fmt_tmp_file_name( "fp-odb-template.kicad_pro" ) ),
            _board_fp( fmt_tmp_file_name( "fp-odb-template.kicad_pcb" ) ),
            _odb_out_dir( std::filesystem::path( footprint_file_path ).parent_path().string() )
    {
        std::filesystem::create_directory( _tmp_dir );
        const auto target_fp_file_path = fmt_tmp_file_name( _fp_file_name );
        std::filesystem::copy_file( footprint_file_path, target_fp_file_path,
                                    std::filesystem::copy_options::overwrite_existing );

        write_content_to_file( fp::kProjectTemplate, _project_fp );
        write_content_to_file( fp::kBoardTemplate, _board_fp );
        write_content_to_file( fp::get_fp_lib_table( _tmp_dir ),
                               fmt_tmp_file_name( "fp-lib-table" ) );
        // remove the file ext of the fp file name
        _fp_file_name = _fp_file_name.substr( 0, _fp_file_name.find_last_of( '.' ) );
    }
    ~FP_ODB_EXPORTER()
    {
        // remove the temporary directory
        std::filesystem::remove_all( _tmp_dir );
    }

private:
};

#endif
