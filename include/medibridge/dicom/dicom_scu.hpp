#pragma once

#include "medibridge/core/types.hpp"
#include "dicom_dataset.hpp"
#include <functional>

namespace medibridge {

/**
 * @brief DICOM Service Class User (Client)
 * Performs C-ECHO, C-STORE, C-FIND, C-MOVE operations
 */
class DicomSCU {
public:
    explicit DicomSCU(const AEConfig& local_config);
    ~DicomSCU();
    
    // Configure remote peer
    void setRemotePeer(const AEConfig& remote);
    
    // C-ECHO - Verify connectivity
    Result<bool> echo();
    
    // C-STORE - Send image to remote
    Result<bool> store(const DicomDataset& dataset);
    Result<bool> storeFile(const std::string& filepath);
    
    // C-FIND - Query remote (Worklist or Study level)
    using FindCallback = std::function<void(const DicomDataset&)>;
    Result<std::vector<DicomDataset>> find(const DicomDataset& query_keys);
    Result<bool> findAsync(const DicomDataset& query_keys, FindCallback callback);
    
    // C-MOVE - Retrieve from remote
    Result<bool> move(const std::string& study_uid, const std::string& dest_ae);
    
    // Connection management
    bool connect();
    void disconnect();
    bool isConnected() const;
    
    // TLS configuration
    void enableTLS(const std::string& cert_path, const std::string& key_path);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
