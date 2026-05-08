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

#ifndef COPILOT_LOGGER_H
#define COPILOT_LOGGER_H

#include <memory>

#include <settings/webview_settings_manager.h>
#include <wx/log.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>

#include <wx/filename.h>
#include <wx/utils.h>


class COPILOT_LOGGER
{
public:
    static COPILOT_LOGGER& Get()
    {
        static COPILOT_LOGGER instance;
        return instance;
    }

    std::shared_ptr<spdlog::logger> logger() const { return m_logger; }

    bool IsEnabled() const { return m_logger != nullptr; }

private:
    COPILOT_LOGGER()
    {
        if( !ShouldEnableLogging() )
            return;

        try
        {
            const wxString logDir = WEBVIEW_SETTINGS_MANAGER::get_instance().get_copilot_setting_dir();

            wxFileName::Mkdir( logDir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL );

            const wxString logPath = wxFileName( logDir, "copilot.log" ).GetFullPath();

            m_logger = spdlog::rotating_logger_mt( "copilot", logPath.ToStdString(),
                                                   5 * 1024 * 1024, // 5 MB
                                                   3                // keep 3 files
            );

            m_logger->set_pattern( "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [thread %t] %v" );

#ifdef DEBUG
            m_logger->set_level( spdlog::level::debug );
#else
            m_logger->set_level( spdlog::level::info );
#endif

            m_logger->flush_on( spdlog::level::info );

            m_logger->info( "COPILOT logger initialized" );
        }
        catch( const spdlog::spdlog_ex& e )
        {
            wxLogError( "Failed to initialize COPILOT logger: %s", e.what() );
        }
    }

    ~COPILOT_LOGGER()
    {
        if( m_logger )
        {
            m_logger->info( "COPILOT logger shutdown" );
            m_logger->flush();
        }

        spdlog::drop( "copilot" );
    }

    bool ShouldEnableLogging() const
    {
        wxString value;

        if( !wxGetEnv( "KICAD_HQ_DEBUG_LIBRARY", &value ) )
            return false;

        value.MakeLower();

        return value == "1" || value == "true" || value == "yes" || value == "on";
    }

private:
    std::shared_ptr<spdlog::logger> m_logger;
};

// clang-format off

#define COPILOT_LOG_TRACE(...) \
    do \
    { \
        auto logger = COPILOT_LOGGER::Get().logger(); \
        if( logger ) \
            logger->trace( __VA_ARGS__ ); \
    } while( 0 )

#define COPILOT_LOG_DEBUG(...) \
    do \
    { \
        auto logger = COPILOT_LOGGER::Get().logger(); \
        if( logger ) \
            logger->debug( __VA_ARGS__ ); \
    } while( 0 )

#define COPILOT_LOG_INFO(...) \
    do \
    { \
        auto logger = COPILOT_LOGGER::Get().logger(); \
        if( logger ) \
            logger->info( __VA_ARGS__ ); \
    } while( 0 )

#define COPILOT_LOG_WARN(...) \
    do \
    { \
        auto logger = COPILOT_LOGGER::Get().logger(); \
        if( logger ) \
            logger->warn( __VA_ARGS__ ); \
    } while( 0 )

#define COPILOT_LOG_ERROR(...) \
    do \
    { \
        auto logger = COPILOT_LOGGER::Get().logger(); \
        if( logger ) \
            logger->error( __VA_ARGS__ ); \
    } while( 0 )

// clang-format on

#endif