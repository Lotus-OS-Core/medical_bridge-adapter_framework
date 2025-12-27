#pragma once

#include "medibridge/core/types.hpp"
#include "dicom_dataset.hpp"
#include <functional>
#include <atomic>

namespace medibridge {

/**
 * @brief DICOM Service Class Provider (Server)
 * Receives C-ECHO, C-STORE, C-FIND requests
 */
class DicomSCP {
public:
    explicit DicomSCP(const AEConfig& config);
    ~DicomSCP();
    
    // Callbacks
    using EchoCallback = std::function<bool(const std::string& calling_ae)>;
    using StoreCallback = std::function<bool(const DicomDataset& dataset, const std::string& calling_ae)>;
    using FindCallback = std::function<std::vector<DicomDataset>(const DicomDataset& query, const std::string& calling_ae)>;
    
    void setEchoCallback(EchoCallback cb);
    void setStoreCallback(StoreCallback cb);
    void setFindCallback(FindCallback cb);
    
    // Server control
    Result<bool> start();
    void stop();
    bool isRunning() const;
    
    // Configuration
    void setStorageDirectory(const std::string& path);
    void setMaxAssociations(size_t max);
    void enableTLS(const std::string& cert_path, const std::string& key_path);
    
    // Accepted transfer syntaxes
    void addAcceptedTransferSyntax(const std::string& ts);
    void clearAcceptedTransferSyntaxes();
    
    // Accepted SOP Classes
    void addAcceptedSOPClass(const std::string& sop_class);
    void acceptAllSOPClasses();

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
