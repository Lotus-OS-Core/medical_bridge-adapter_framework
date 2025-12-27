#pragma once

#include <string>
#include <map>
#include <memory>
#include <vector>
#include <functional>
#include <optional>

namespace medibridge {

// Common metadata map
using MetadataMap = std::map<std::string, std::string>;

// Result type for operations
template<typename T>
struct Result {
    bool success;
    T value;
    std::string error;
    
    static Result<T> Ok(T val) { return {true, std::move(val), ""}; }
    static Result<T> Fail(std::string err) { return {false, T{}, std::move(err)}; }
};

// Connection info
struct ConnectionInfo {
    std::string host;
    uint16_t port;
    bool use_tls = false;
    std::string cert_path;
    std::string key_path;
};

// DICOM AE Title configuration
struct AEConfig {
    std::string ae_title;
    std::string host;
    uint16_t port;
    std::vector<std::string> transfer_syntaxes;
};

// HL7 configuration
struct HL7Config {
    std::string sending_app;
    std::string sending_facility;
    std::string receiving_app;
    std::string receiving_facility;
    uint16_t listen_port = 2575;
};

// FHIR configuration
struct FHIRConfig {
    std::string base_url;
    std::string auth_token;
    bool use_oauth2 = false;
    std::string client_id;
    std::string client_secret;
};

} // namespace medibridge
