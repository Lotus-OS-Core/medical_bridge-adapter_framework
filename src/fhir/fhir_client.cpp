#include "medibridge/fhir/fhir_client.hpp"
#include "medibridge/core/logger.hpp"
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <sstream>
#include <thread>
#include <regex>

namespace medibridge {

using boost::asio::ip::tcp;

struct FHIRClient::Impl {
    FHIRConfig config;
    std::string auth_token;
    int timeout_ms = 30000;
    int retry_count = 3;
    
    // Parse URL into host, port, path
    struct UrlParts {
        bool use_ssl;
        std::string host;
        std::string port;
        std::string path;
    };
    
    UrlParts parseUrl(const std::string& url) {
        UrlParts parts;
        parts.use_ssl = url.substr(0, 5) == "https";
        
        std::regex url_regex(R"(https?://([^:/]+)(?::(\d+))?(/.*)?)", std::regex::icase);
        std::smatch match;
        
        if (std::regex_match(url, match, url_regex)) {
            parts.host = match[1];
            parts.port = match[2].length() > 0 ? match[2] : (parts.use_ssl ? "443" : "80");
            parts.path = match[3].length() > 0 ? match[3] : "/";
        }
        
        return parts;
    }
    
    std::string buildRequest(const std::string& method, const std::string& path,
                            const std::string& body = "") {
        std::ostringstream ss;
        ss << method << " " << path << " HTTP/1.1\r\n";
        
        auto url_parts = parseUrl(config.base_url);
        ss << "Host: " << url_parts.host << "\r\n";
        ss << "Accept: application/fhir+json\r\n";
        ss << "Content-Type: application/fhir+json\r\n";
        
        if (!auth_token.empty()) {
            ss << "Authorization: Bearer " << auth_token << "\r\n";
        }
        
        if (!body.empty()) {
            ss << "Content-Length: " << body.size() << "\r\n";
        }
        
        ss << "Connection: close\r\n";
        ss << "\r\n";
        
        if (!body.empty()) {
            ss << body;
        }
        
        return ss.str();
    }
    
    std::pair<int, std::string> sendRequest(const std::string& request) {
        try {
            auto url_parts = parseUrl(config.base_url);
            
            boost::asio::io_context io_context;
            tcp::resolver resolver(io_context);
            auto endpoints = resolver.resolve(url_parts.host, url_parts.port);
            
            tcp::socket socket(io_context);
            boost::asio::connect(socket, endpoints);
            
            boost::asio::write(socket, boost::asio::buffer(request));
            
            // Read response
            std::string response;
            std::array<char, 8192> buffer;
            boost::system::error_code ec;
            
            while (size_t len = socket.read_some(boost::asio::buffer(buffer), ec)) {
                response.append(buffer.data(), len);
                if (ec) break;
            }
            
            // Parse status code
            int status_code = 0;
            size_t status_pos = response.find(' ');
            if (status_pos != std::string::npos) {
                status_code = std::stoi(response.substr(status_pos + 1, 3));
            }
            
            // Extract body
            size_t body_pos = response.find("\r\n\r\n");
            std::string body = (body_pos != std::string::npos) 
                ? response.substr(body_pos + 4) : "";
            
            return {status_code, body};
            
        } catch (const std::exception& e) {
            MB_LOG_ERROR("FHIR request failed: " + std::string(e.what()));
            return {0, ""};
        }
    }
};

FHIRClient::FHIRClient(const FHIRConfig& config) 
    : pImpl(std::make_unique<Impl>()) {
    pImpl->config = config;
    pImpl->auth_token = config.auth_token;
}

FHIRClient::~FHIRClient() = default;

Result<FHIRResource> FHIRClient::read(const std::string& resource_type, const std::string& id) {
    std::string path = "/" + resource_type + "/" + id;
    auto url_parts = pImpl->parseUrl(pImpl->config.base_url);
    
    std::string request = pImpl->buildRequest("GET", url_parts.path + path);
    auto [status, body] = pImpl->sendRequest(request);
    
    if (status >= 200 && status < 300) {
        FHIRResource resource(body, true);
        MB_LOG_DEBUG("FHIR GET " + resource_type + "/" + id + " -> " + std::to_string(status));
        return Result<FHIRResource>::Ok(std::move(resource));
    }
    
    return Result<FHIRResource>::Fail("HTTP " + std::to_string(status));
}

Result<FHIRResource> FHIRClient::create(const FHIRResource& resource) {
    std::string path = "/" + resource.getResourceType();
    auto url_parts = pImpl->parseUrl(pImpl->config.base_url);
    
    std::string body = resource.toJson();
    std::string request = pImpl->buildRequest("POST", url_parts.path + path, body);
    auto [status, response_body] = pImpl->sendRequest(request);
    
    if (status == 201 || status == 200) {
        FHIRResource created(response_body, true);
        MB_LOG_INFO("FHIR CREATE " + resource.getResourceType() + " -> " + created.getId());
        return Result<FHIRResource>::Ok(std::move(created));
    }
    
    return Result<FHIRResource>::Fail("HTTP " + std::to_string(status));
}

Result<FHIRResource> FHIRClient::update(const FHIRResource& resource) {
    std::string path = "/" + resource.getResourceType() + "/" + resource.getId();
    auto url_parts = pImpl->parseUrl(pImpl->config.base_url);
    
    std::string body = resource.toJson();
    std::string request = pImpl->buildRequest("PUT", url_parts.path + path, body);
    auto [status, response_body] = pImpl->sendRequest(request);
    
    if (status >= 200 && status < 300) {
        FHIRResource updated(response_body, true);
        MB_LOG_INFO("FHIR UPDATE " + resource.getResourceType() + "/" + resource.getId());
        return Result<FHIRResource>::Ok(std::move(updated));
    }
    
    return Result<FHIRResource>::Fail("HTTP " + std::to_string(status));
}

Result<bool> FHIRClient::remove(const std::string& resource_type, const std::string& id) {
    std::string path = "/" + resource_type + "/" + id;
    auto url_parts = pImpl->parseUrl(pImpl->config.base_url);
    
    std::string request = pImpl->buildRequest("DELETE", url_parts.path + path);
    auto [status, body] = pImpl->sendRequest(request);
    
    if (status >= 200 && status < 300) {
        MB_LOG_INFO("FHIR DELETE " + resource_type + "/" + id);
        return Result<bool>::Ok(true);
    }
    
    return Result<bool>::Fail("HTTP " + std::to_string(status));
}

Result<std::vector<FHIRResource>> FHIRClient::search(const std::string& resource_type,
                                                      const MetadataMap& params) {
    std::string path = "/" + resource_type + "?";
    for (const auto& [key, value] : params) {
        path += key + "=" + value + "&";
    }
    if (path.back() == '&') path.pop_back();
    
    auto url_parts = pImpl->parseUrl(pImpl->config.base_url);
    std::string request = pImpl->buildRequest("GET", url_parts.path + path);
    auto [status, body] = pImpl->sendRequest(request);
    
    if (status >= 200 && status < 300) {
        // Parse bundle (simplified - just return empty for demo)
        std::vector<FHIRResource> results;
        MB_LOG_DEBUG("FHIR SEARCH " + resource_type + " -> " + std::to_string(results.size()) + " results");
        return Result<std::vector<FHIRResource>>::Ok(std::move(results));
    }
    
    return Result<std::vector<FHIRResource>>::Fail("HTTP " + std::to_string(status));
}

void FHIRClient::readAsync(const std::string& resource_type, const std::string& id, ResourceCallback cb) {
    std::thread([this, resource_type, id, cb]() {
        auto result = read(resource_type, id);
        if (cb) cb(std::move(result));
    }).detach();
}

void FHIRClient::createAsync(const FHIRResource& resource, ResourceCallback cb) {
    std::thread([this, resource, cb]() {
        auto result = create(resource);
        if (cb) cb(std::move(result));
    }).detach();
}

void FHIRClient::searchAsync(const std::string& resource_type, const MetadataMap& params, SearchCallback cb) {
    std::thread([this, resource_type, params, cb]() {
        auto result = search(resource_type, params);
        if (cb) cb(std::move(result));
    }).detach();
}

Result<std::vector<FHIRResource>> FHIRClient::batch(const std::vector<FHIRResource>& resources) {
    // Create transaction bundle
    std::vector<FHIRResource> results;
    
    for (const auto& resource : resources) {
        auto result = create(resource);
        if (result.success) {
            results.push_back(std::move(result.value));
        }
    }
    
    return Result<std::vector<FHIRResource>>::Ok(std::move(results));
}

Result<FHIRResource> FHIRClient::getCapabilityStatement() {
    return read("metadata", "");
}

void FHIRClient::setAuthToken(const std::string& token) {
    pImpl->auth_token = token;
}

Result<bool> FHIRClient::authenticateOAuth2() {
    // OAuth2 flow would go here
    MB_LOG_INFO("OAuth2 authentication not implemented");
    return Result<bool>::Fail("Not implemented");
}

void FHIRClient::setTimeout(int milliseconds) {
    pImpl->timeout_ms = milliseconds;
}

void FHIRClient::setRetryCount(int count) {
    pImpl->retry_count = count;
}

} // namespace medibridge
