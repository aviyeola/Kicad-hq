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

#ifndef HTTPLIB_WRAPPER_H
#define HTTPLIB_WRAPPER_H

#include <kicad_curl/kicad_curl.h>
#include <kicad_curl/kicad_curl_easy.h>

#include <string>
#include <memory>
#include <vector>
#include <map>
#include <functional>
#include <sstream>
#include <iomanip>
#include <random>

namespace copilot_curl
{

class CopilotCurlEasy : public KICAD_CURL_EASY
{
public:
    CopilotCurlEasy() = default;

    bool SetPostFields( const char* aData, size_t aSize )
    {
        if( curl_easy_setopt( GetCurl(), CURLOPT_POSTFIELDS, aData ) != CURLE_OK )
            return false;

        if( curl_easy_setopt( GetCurl(), CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>( aSize ) ) != CURLE_OK )
            return false;

        return true;
    }
};

} // namespace copilot_curl

namespace httplib
{

enum class Error
{
    Success = 0,
    Unknown,
    Connection,
    BindIPAddress,
    Read,
    Write,
    ExceedRedirectCount,
    Canceled,
    SSLConnection,
    SSLLoadingCerts,
    SSLServerVerification,
    SSLServerHostnameVerification,
    UnsupportedMultipartBoundaryChars,
    Compression,
    ConnectionTimeout,
    ProxyConnection,
};

inline std::string to_string( Error error )
{
    switch( error )
    {
    case Error::Success: return "Success";
    case Error::Unknown: return "Unknown error";
    case Error::Connection: return "Connection error";
    case Error::BindIPAddress: return "Failed to bind IP address";
    case Error::Read: return "Read error";
    case Error::Write: return "Write error";
    case Error::ExceedRedirectCount: return "Too many redirects";
    case Error::Canceled: return "Request canceled";
    case Error::SSLConnection: return "SSL connection error";
    case Error::SSLLoadingCerts: return "Failed to load SSL certificates";
    case Error::SSLServerVerification: return "SSL server verification failed";
    case Error::SSLServerHostnameVerification: return "SSL hostname verification failed";
    case Error::UnsupportedMultipartBoundaryChars: return "Unsupported multipart boundary";
    case Error::Compression: return "Compression error";
    case Error::ConnectionTimeout: return "Connection timeout";
    case Error::ProxyConnection: return "Proxy connection error";
    default: return "Unknown error";
    }
}

using Headers = std::map<std::string, std::string>;

struct MultipartFormData
{
    std::string name;
    std::string content;
    std::string filename;
    std::string content_type;
};

using MultipartFormDataItems = std::vector<MultipartFormData>;

struct Response
{
    int         status = -1;
    std::string body;
    Headers     headers;
};

class Result
{
public:
    Result() = default;
    Result( std::unique_ptr<Response>&& res, Error err ) :
            res_( std::move( res ) ),
            err_( err )
    {
    }

         operator bool() const { return res_ != nullptr && err_ == Error::Success; }
    bool operator==( std::nullptr_t ) const { return res_ == nullptr; }
    bool operator!=( std::nullptr_t ) const { return res_ != nullptr; }

    const Response& operator*() const { return *res_; }
    Response&       operator*() { return *res_; }
    const Response* operator->() const { return res_.get(); }
    Response*       operator->() { return res_.get(); }

    const Response& value() const { return *res_; }
    Response&       value() { return *res_; }

    Error error() const { return err_; }

private:
    std::unique_ptr<Response> res_;
    Error                     err_ = Error::Unknown;
};

namespace detail
{

    inline std::string generate_boundary()
    {
        static const char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

        std::random_device              rd;
        std::mt19937                    gen( rd() );
        std::uniform_int_distribution<> dis( 0, sizeof( chars ) - 2 );

        std::string boundary = "----KiCadFormBoundary";

        for( int i = 0; i < 24; ++i )
            boundary += chars[dis( gen )];

        return boundary;
    }

    inline std::string encode_multipart_formdata( const MultipartFormDataItems& items, const std::string& boundary )
    {
        std::string body;

        for( const auto& item : items )
        {
            body += "--" + boundary + "\r\n";

            body += "Content-Disposition: form-data; name=\"";
            body += item.name;
            body += "\"";

            if( !item.filename.empty() )
            {
                body += "; filename=\"";
                body += item.filename;
                body += "\"";
            }

            body += "\r\n";

            if( !item.content_type.empty() )
            {
                body += "Content-Type: ";
                body += item.content_type;
                body += "\r\n";
            }

            body += "\r\n";

            // binary-safe append
            body.append( item.content.data(), item.content.size() );

            body += "\r\n";
        }

        body += "--" + boundary + "--\r\n";

        return body;
    }

} // namespace detail

class Client
{
public:
    explicit Client( const std::string& host, int port = 80, const std::string& scheme = "http" ) :
            m_host( host ),
            m_port( port ),
            m_scheme( scheme )
    {
    }

    Result Get( const std::string& path, const Headers& headers )
    {
        std::string url = m_scheme + "://" + m_host + ":" + std::to_string( m_port ) + path;

        KICAD_CURL_EASY curl;
        curl.SetURL( url );
        curl.SetFollowRedirects( true );

        for( const auto& header : headers )
        {
            curl.SetHeader( header.first, header.second );
        }

        int ret = curl.Perform();

        if( ret != CURLE_OK )
        {
            return Result( nullptr, Error::Connection );
        }

        int  status_code = curl.GetResponseStatusCode();
        auto response = std::make_unique<Response>();
        response->status = status_code;
        response->body = curl.GetBuffer();

        return Result( std::move( response ),
                       status_code >= 200 && status_code < 300 ? Error::Success : Error::Unknown );
    }

    Result Get( const std::string& path ) { return Get( path, Headers{} ); }

    Result Post( const std::string& path, const std::string& body, const std::string& content_type )
    {
        std::string url = m_scheme + "://" + m_host + ":" + std::to_string( m_port ) + path;

        copilot_curl::CopilotCurlEasy curl;
        curl.SetURL( url );
        curl.SetHeader( "Content-Type", content_type );
        curl.SetHeader( "Content-Length", std::to_string( body.size() ) );
        curl.SetPostFields( body.data(), body.size() );

        int ret = curl.Perform();

        if( ret != CURLE_OK )
        {
            return Result( nullptr, Error::Connection );
        }

        int  status_code = curl.GetResponseStatusCode();
        auto response = std::make_unique<Response>();
        response->status = status_code;
        response->body = curl.GetBuffer();

        return Result( std::move( response ),
                       status_code >= 200 && status_code < 300 ? Error::Success : Error::Unknown );
    }

    Result Post( const std::string& path, const char* body, size_t content_length, const std::string& content_type )
    {
        std::string url = m_scheme + "://" + m_host + ":" + std::to_string( m_port ) + path;

        copilot_curl::CopilotCurlEasy curl;
        curl.SetURL( url );
        curl.SetHeader( "Content-Type", content_type );
        curl.SetHeader( "Content-Length", std::to_string( content_length ) );
        curl.SetPostFields( body, content_length );

        int ret = curl.Perform();

        if( ret != CURLE_OK )
        {
            return Result( nullptr, Error::Connection );
        }

        int  status_code = curl.GetResponseStatusCode();
        auto response = std::make_unique<Response>();
        response->status = status_code;
        response->body = curl.GetBuffer();

        return Result( std::move( response ),
                       status_code >= 200 && status_code < 300 ? Error::Success : Error::Unknown );
    }

    Result Post( const std::string& path, const Headers& headers, const MultipartFormDataItems& items )
    {
        std::string url = m_scheme + "://" + m_host + ":" + std::to_string( m_port ) + path;
        std::string boundary = detail::generate_boundary();
        std::string content_type = "multipart/form-data; boundary=" + boundary;
        std::string body = detail::encode_multipart_formdata( items, boundary );

        copilot_curl::CopilotCurlEasy curl;
        curl.SetURL( url );
        curl.SetHeader( "Content-Type", content_type );
        curl.SetHeader( "Content-Length", std::to_string( body.size() ) );

        for( const auto& header : headers )
        {
            curl.SetHeader( header.first, header.second );
        }

        curl.SetPostFields( body.data(), body.size() );

        int ret = curl.Perform();

        if( ret != CURLE_OK )
        {
            return Result( nullptr, Error::Connection );
        }

        int  status_code = curl.GetResponseStatusCode();
        auto response = std::make_unique<Response>();
        response->status = status_code;
        response->body = curl.GetBuffer();

        return Result( std::move( response ),
                       status_code >= 200 && status_code < 300 ? Error::Success : Error::Unknown );
    }

    Result Post( const std::string& path, const MultipartFormDataItems& items )
    {
        return Post( path, Headers{}, items );
    }

private:
    std::string m_host;
    int         m_port;
    std::string m_scheme;
};

class SSLClient : public Client
{
public:
    explicit SSLClient( const std::string& host, int port = 443 ) :
            Client( host, port, "https" )
    {
    }
};

} // namespace httplib

#endif // HTTPLIB_WRAPPER_H
