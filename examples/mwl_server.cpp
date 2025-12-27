/**
 * @file mwl_server.cpp
 * @brief Example: HL7 to DICOM Modality Worklist Server
 * Receives HL7 ORM orders and serves them via DICOM MWL
 */

#include <medibridge/medibridge.hpp>
#include <iostream>
#include <vector>
#include <mutex>

using namespace medibridge;

// In-memory worklist storage
std::vector<DicomDataset> worklist;
std::mutex worklist_mutex;

// Convert HL7 ORM to DICOM MWL item
DicomDataset hl7ToMWL(const HL7Message& orm) {
    DicomDataset mwl;
    
    // Extract patient info from PID segment
    auto pid = orm.getPID();
    mwl.setPatientId(pid["patient_id"]);
    mwl.setPatientName(pid["patient_name"]);
    
    // Extract order info from OBR segment
    auto obr = orm.getOBR();
    mwl.setAccessionNumber(obr["accession_number"]);
    mwl.setModality(obr["modality"]);
    
    // Set scheduled procedure info
    mwl.setTag(0x0040, 0x0100, obr["scheduled_datetime"]); // Scheduled Procedure Step Sequence
    
    return mwl;
}

int main(int argc, char* argv[]) {
    medibridge::initialize();
    
    Logger::instance().setLevel(LogLevel::Info);
    Logger::instance().enableConsole(true);
    
    MB_LOG_INFO("MWL Server starting...");
    
    // ===== HL7 Listener for ORM messages =====
    HL7Config hl7_config;
    hl7_config.listen_port = 2575;
    hl7_config.receiving_app = "MWL_SERVER";
    hl7_config.receiving_facility = "HOSPITAL";
    
    MLLPHandler hl7_handler(hl7_config);
    
    hl7_handler.setMessageCallback([](const HL7Message& msg) {
        MB_LOG_INFO("Received HL7: " + msg.getMessageType());
        
        if (msg.getMessageType() == "ORM^O01") {
            // Order message - add to worklist
            DicomDataset mwl = hl7ToMWL(msg);
            
            {
                std::lock_guard<std::mutex> lock(worklist_mutex);
                worklist.push_back(mwl);
            }
            
            MB_LOG_INFO("Added order to worklist: " + 
                       mwl.getAccessionNumber().value_or("N/A"));
            
            Logger::instance().audit("ADD_WORKLIST", "HL7", 
                mwl.getAccessionNumber().value_or(""), true);
        }
        
        // Return ACK
        return msg.createACK(true);
    });
    
    hl7_handler.startServer();
    MB_LOG_INFO("HL7 listener on port 2575");
    
    // ===== DICOM SCP for MWL queries =====
    AEConfig dicom_config;
    dicom_config.ae_title = "MWL_SCP";
    dicom_config.port = 104;
    
    DicomSCP scp(dicom_config);
    
    scp.setFindCallback([](const DicomDataset& query, const std::string& calling_ae) {
        MB_LOG_INFO("MWL query from: " + calling_ae);
        
        std::vector<DicomDataset> results;
        
        // Filter worklist based on query keys
        std::string query_patient = query.getPatientId();
        std::string query_modality = query.getModality();
        
        std::lock_guard<std::mutex> lock(worklist_mutex);
        for (const auto& item : worklist) {
            bool match = true;
            
            if (!query_patient.empty() && item.getPatientId() != query_patient) {
                match = false;
            }
            if (!query_modality.empty() && item.getModality() != query_modality) {
                match = false;
            }
            
            if (match) {
                results.push_back(item);
            }
        }
        
        MB_LOG_INFO("Returning " + std::to_string(results.size()) + " worklist items");
        return results;
    });
    
    scp.setEchoCallback([](const std::string& ae) {
        MB_LOG_INFO("Echo from: " + ae);
        return true;
    });
    
    scp.start();
    MB_LOG_INFO("DICOM MWL SCP on port 104");
    
    MB_LOG_INFO("MWL Server ready. Press Ctrl+C to stop.");
    
    while (scp.isRunning()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    hl7_handler.stopServer();
    medibridge::shutdown();
    return 0;
}
