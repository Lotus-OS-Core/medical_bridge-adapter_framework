#pragma once

#include "medibridge/medibridge.hpp"
#include <map>
#include <functional>

namespace medibridge {

/**
 * @brief Unified Protocol Handler
 * Provides a single entry point for all medical protocols (DICOM, HL7, FHIR)
 * Enables seamless cross-protocol communication and data transformation
 */
class UnifiedProtocol {
public:
    static UnifiedProtocol& instance();
    
    // ===== Configuration =====
    void configure(const AEConfig& dicom_config);
    void configure(const HL7Config& hl7_config);
    void configure(const FHIRConfig& fhir_config);
    
    // ===== Server Mode - Start listeners =====
    Result<bool> startDicomServer();
    Result<bool> startHL7Server();
    void stopAll();
    
    // ===== Unified Message Handling =====
    using MessageCallback = std::function<void(std::shared_ptr<IMedicalObject>)>;
    void setOnImageReceived(MessageCallback cb);
    void setOnOrderReceived(MessageCallback cb);
    void setOnPatientUpdate(MessageCallback cb);
    
    // ===== Cross-Protocol Operations =====
    
    // Send patient data to all configured endpoints
    Result<bool> broadcastPatient(const std::string& patient_id, const MetadataMap& data);
    
    // Sync order from HL7 to DICOM worklist
    Result<bool> syncOrderToWorklist(const HL7Message& order);
    
    // Sync study info from DICOM to FHIR
    Result<bool> syncStudyToFHIR(const DicomDataset& dataset);
    
    // Query patient across all sources
    Result<std::vector<MetadataMap>> queryPatient(const std::string& patient_id);
    
    // ===== Protocol-Specific Access =====
    DicomSCU& getDicomClient();
    DicomSCP& getDicomServer();
    MLLPHandler& getHL7Handler();
    FHIRClient& getFHIRClient();
    
    // ===== Mappers =====
    std::shared_ptr<DicomDataset> hl7ToWorklist(const HL7Message& msg);
    std::shared_ptr<FHIRResource> dicomToImagingStudy(const DicomDataset& ds);
    std::shared_ptr<HL7Message> fhirToHL7(const FHIRResource& resource);

private:
    UnifiedProtocol();
    ~UnifiedProtocol();
    UnifiedProtocol(const UnifiedProtocol&) = delete;
    UnifiedProtocol& operator=(const UnifiedProtocol&) = delete;
    
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

/**
 * @brief Standard Solution Configuration
 * Pre-configured setup for common deployment scenarios
 */
struct StandardConfig {
    // DICOM settings
    std::string dicom_ae_title = "MEDIBRIDGE";
    uint16_t dicom_port = 11112;
    std::string dicom_storage_path = "./storage";
    
    // HL7 settings
    uint16_t hl7_port = 2575;
    std::string hl7_app_name = "MEDIBRIDGE";
    std::string hl7_facility = "HOSPITAL";
    
    // FHIR settings
    std::string fhir_base_url;
    std::string fhir_auth_token;
    
    // Routing
    std::map<std::string, AEConfig> pacs_destinations; // modality -> PACS
    
    // Features
    bool enable_worklist = true;
    bool enable_storage = true;
    bool enable_forwarding = true;
    bool enable_fhir_sync = false;
    
    // Load from config file
    static StandardConfig fromFile(const std::string& path);
    
    // Save to config file
    void saveToFile(const std::string& path) const;
};

/**
 * @brief Standard PACS Solution
 * Complete out-of-the-box solution using UnifiedProtocol
 */
class StandardPACSSolution {
public:
    explicit StandardPACSSolution(const StandardConfig& config);
    ~StandardPACSSolution();
    
    // Start all services
    Result<bool> start();
    
    // Stop all services
    void stop();
    
    // Check if running
    bool isRunning() const;
    
    // Add routing rule
    void addRoute(const std::string& modality, const AEConfig& destination);
    
    // Get statistics
    struct Stats {
        size_t images_received = 0;
        size_t images_forwarded = 0;
        size_t hl7_messages_received = 0;
        size_t fhir_requests = 0;
        size_t errors = 0;
    };
    Stats getStats() const;
    
    // Access underlying protocol
    UnifiedProtocol& protocol();

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
