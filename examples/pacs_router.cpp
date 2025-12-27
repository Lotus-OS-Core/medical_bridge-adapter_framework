/**
 * @file pacs_router.cpp
 * @brief Example: DICOM Router that receives images and forwards to PACS
 */

#include <medibridge/medibridge.hpp>
#include <iostream>
#include <map>

using namespace medibridge;

// Routing rules: modality -> destination AE
std::map<std::string, AEConfig> routing_table;

void setupRouting() {
    // CT scans go to PACS_A
    routing_table["CT"] = {"PACS_A", "192.168.1.100", 104, {}};
    
    // MR scans go to PACS_B
    routing_table["MR"] = {"PACS_B", "192.168.1.101", 104, {}};
    
    // Default destination
    routing_table["DEFAULT"] = {"PACS_MAIN", "192.168.1.50", 104, {}};
}

int main(int argc, char* argv[]) {
    medibridge::initialize();
    
    // Configure logging
    Logger::instance().setLevel(LogLevel::Info);
    Logger::instance().enableConsole(true);
    
    MB_LOG_INFO("PACS Router starting...");
    
    setupRouting();
    
    // Configure our local AE
    AEConfig local_config;
    local_config.ae_title = "ROUTER";
    local_config.host = "0.0.0.0";
    local_config.port = 11112;
    
    // Create SCP to receive images
    DicomSCP scp(local_config);
    scp.acceptAllSOPClasses();
    
    // Handle incoming images
    scp.setStoreCallback([](const DicomDataset& dataset, const std::string& calling_ae) {
        MB_LOG_INFO("Received image from " + calling_ae);
        
        std::string modality = dataset.getModality();
        std::string patient_id = dataset.getPatientId();
        std::string study_uid = dataset.getStudyInstanceUID();
        
        MB_LOG_INFO("Modality: " + modality + ", Patient: " + patient_id);
        
        // Determine destination based on modality
        AEConfig dest = routing_table.count(modality) 
            ? routing_table[modality] 
            : routing_table["DEFAULT"];
        
        MB_LOG_INFO("Routing to: " + dest.ae_title);
        
        // Forward to destination PACS
        AEConfig local{"ROUTER", "localhost", 11112, {}};
        DicomSCU scu(local);
        scu.setRemotePeer(dest);
        
        auto result = scu.store(dataset);
        if (result.success) {
            MB_LOG_INFO("Successfully forwarded to " + dest.ae_title);
            Logger::instance().audit("FORWARD", "SYSTEM", study_uid, true);
        } else {
            MB_LOG_ERROR("Forward failed: " + result.error);
            Logger::instance().audit("FORWARD", "SYSTEM", study_uid, false);
        }
        
        return result.success;
    });
    
    // Handle C-ECHO
    scp.setEchoCallback([](const std::string& calling_ae) {
        MB_LOG_INFO("Echo from: " + calling_ae);
        return true;
    });
    
    // Start server
    auto result = scp.start();
    if (!result.success) {
        MB_LOG_CRITICAL("Failed to start SCP: " + result.error);
        return 1;
    }
    
    MB_LOG_INFO("PACS Router listening on port " + std::to_string(local_config.port));
    MB_LOG_INFO("Press Ctrl+C to stop");
    
    // Run until interrupted
    while (scp.isRunning()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    medibridge::shutdown();
    return 0;
}
