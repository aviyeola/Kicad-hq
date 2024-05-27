/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright (C) 2023 Ethan Chien <liangtie.qian@gmail.com>
 * Copyright (C) 2023 KiCad Developers, see AUTHORS.txt for contributors.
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


#ifndef JOB_INPUT_FILE_PATH_H
#define JOB_INPUT_FILE_PATH_H

#include <string>
#include <filesystem>
#include <vector>
#include <map>


namespace fs = std::filesystem;

class JOB_INPUT_FILE_PATH
{
public:
    auto GetJobInputDir() const { return getDirectoryFromPath( _job_input_file_path ); }

    void SetJobInputFilePath( const std::string& aJobInputFilePath )
    {
        _job_input_file_path = aJobInputFilePath;
        _vrml_map = findFiles( fs::path( GetJobInputDir() ), ".wrl" );
    }


    auto MatchFile( const std::string& aFileName ) const -> std::string
    {
        auto fn = extractFilename( aFileName );
        if( auto it = _vrml_map.find( fn ); it != _vrml_map.end() )
        {
            return it->second;
        }
        return  {};
    }

    auto GetJobInputFilePath() const { return _job_input_file_path; }

    static std::map<std::string, std::string> findFiles( const fs::path&    directory,
                                                         const std::string& extension )
    {
        std::map<std::string, std::string> fileMap;
        for( const auto& entry : fs::recursive_directory_iterator( directory ) )
        {
            if( fs::is_regular_file( entry ) && entry.path().extension() == extension )
            {
                fileMap[entry.path().filename().string()] = entry.path().string();
            }
        }
        return fileMap;
    }

    static std::string getDirectoryFromPath( const std::string& filePath )
    {
        // Find the last occurrence of directory separator
        size_t found = filePath.find_last_of( "/\\" );

        if( found != std::string::npos )
        {
            // Extract the directory
            return filePath.substr( 0, found );
        }

        // If no directory separator is found, return an empty string
        return "";
    }
    static JOB_INPUT_FILE_PATH& GetInstance()
    {
        static JOB_INPUT_FILE_PATH instance;
        return instance;
    }

    static std::string extractFilename( const std::string& filePath )
    {
        // Find the last occurrence of directory separator
        size_t lastSlash = filePath.find_last_of( "/\\" );

        // Extract the filename substring starting from the last directory separator
        std::string filename = filePath.substr( lastSlash + 1 );

        return filename;
    }

private:
    std::string                        _job_input_file_path;
    std::map<std::string, std::string> _vrml_map;
};

#endif
