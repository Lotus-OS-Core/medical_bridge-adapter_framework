#pragma once

#include "medibridge/core/types.hpp"
#include "fhir_resource.hpp"
#include <functional>

namespace medibridge {

/**
 * @brief FHIR RESTful Client
 */
class FHIRClient {
public:
    explicit FHIRClient(const FHIRConfig& config);
    ~FHIRClient();
    
    // CRUD Operations
    Result<FHIRResource> read(const std::string& resource_type, const std::string& id);
    Result<FHIRResource> create(const FHIRResource& resource);
    Result<FHIRResource> update(const FHIRResource& resource);
    Result<bool> remove(const std::string& resource_type, const std::string& id);
    
    // Search
    Result<std::vector<FHIRResource>> search(const std::string& resource_type, 
                                              const MetadataMap& params);
    
    // Async operations
    using ResourceCallback = std::function<void(Result<FHIRResource>)>;
    using SearchCallback = std::function<void(Result<std::vector<FHIRResource>>)>;
    
    void readAsync(const std::string& resource_type, const std::string& id, ResourceCallback cb);
    void createAsync(const FHIRResource& resource, ResourceCallback cb);
    void searchAsync(const std::string& resource_type, const MetadataMap& params, SearchCallback cb);
    
    // Batch/Transaction
    Result<std::vector<FHIRResource>> batch(const std::vector<FHIRResource>& resources);
    
    // Server metadata
    Result<FHIRResource> getCapabilityStatement();
    
    // Authentication
    void setAuthToken(const std::string& token);
    Result<bool> authenticateOAuth2();
    
    // Configuration
    void setTimeout(int milliseconds);
    void setRetryCount(int count);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
