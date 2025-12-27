/**
 * @file standard_solution.cpp
 * @brief Complete PACS integration solution using MediBridge++
 * 
 * This example demonstrates a full-featured PACS adaptor that:
 * - Receives DICOM images and routes based on modality
 * - Receives HL7 orders and serves them as DICOM worklist
 * - Optionally syncs to FHIR server
 */

#include <medibridge/medibridge.hpp>
#include <medibridge/protocol/unified_protocol.hpp>
#include <iostream>
#include <csignal>

using namespace medibridge;

// Global for signal handler
StandardPACSSolution* g_solution = nullptr;

void signalHandler(int signum) {
    std::cout << "\nReceived signal " << signum << ", shutting down...\n";
    if (g_solution) {
        g_solution->stop();
    }
}

void printUsage(const char* prog) {
    std::cout << "Usage: " << prog << " [config_file]\n\n";
    std::cout << "If no config file is provided, defaults will be used.\n\n";
    std::cout << "Default settings:\n";
    std::cout << "  DICOM AE Title: MEDIBRIDGE\n";
    std::cout << "  DICOM Port: 11112\n";
    std::cout << "  HL7 Port: 2575\n";
}

int main(int argc, char* argv[]) {
    std::cout << R"(
  __  __          _ _ ____       _     _             _     _     
 |  \/  | ___  __| (_) __ ) _ __(_) __| | __ _  ___ | |_| |_   
 | |\/| |/ _ \/ _` | |  _ \| '__| |/ _` |/ _` |/ _ \| __| __|  
 | |  | |  __/ (_| | | |_) | |  | | (_| | (_| |  __/| |_| |_   
 |_|  |_|\___|\__,_|_|____/|_|  |_|\__,_|\__, |\___| \__|\__|  
                                         |___/                  
    Standard PACS Solution v1.0
    )" << "\n";

    // Initialize library
    medibridge::initialize();
    
    // Configure logging
    Logger::instance().setLevel(LogLevel::Info);
    Logger::instance().enableConsole(true);
    Logger::instance().setAnonymizeMode(false); // Set true for production
    
    // Load configuration
    StandardConfig config;
    
    if (argc > 1) {
        std::string arg = argv[1];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
        config = StandardConfig::fromFile(argv[1]);
        MB_LOG_INFO("Loaded configuration from: " + std::string(argv[1]));
    } else {
        // Use defaults
        config.dicom_ae_title = "MEDIBRIDGE";
        config.dicom_port = 11112;
        config.dicom_storage_path = "./storage";
        
        config.hl7_port = 2575;
        config.hl7_app_name = "MEDIBRIDGE";
        config.hl7_facility = "HOSPITAL";
        
        config.enable_worklist = true;
        config.enable_storage = true;
        config.enable_forwarding = true;
        
        // Default routing
        config.pacs_destinations["CT"] = {"PACS_CT", "192.168.1.100", 104, {}};
        config.pacs_destinations["MR"] = {"PACS_MR", "192.168.1.101", 104, {}};
        config.pacs_destinations["DEFAULT"] = {"PACS_MAIN", "192.168.1.50", 104, {}};
        
        MB_LOG_INFO("Using default configuration");
    }
    
    // Print configuration
    std::cout << "\n=== Configuration ===\n";
    std::cout << "DICOM AE Title: " << config.dicom_ae_title << "\n";
    std::cout << "DICOM Port: " << config.dicom_port << "\n";
    std::cout << "HL7 Port: " << config.hl7_port << "\n";
    std::cout << "Storage Path: " << config.dicom_storage_path << "\n";
    std::cout << "Worklist: " << (config.enable_worklist ? "Enabled" : "Disabled") << "\n";
    std::cout << "Forwarding: " << (config.enable_forwarding ? "Enabled" : "Disabled") << "\n";
    std::cout << "\n";
    
    // Create solution
    StandardPACSSolution solution(config);
    g_solution = &solution;
    
    // Set up signal handlers
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // Set up custom event handlers
    solution.protocol().setOnImageReceived([](std::shared_ptr<IMedicalObject> obj) {
        auto ds = std::dynamic_pointer_cast<DicomDataset>(obj);
        if (ds) {
            MB_LOG_INFO("Image: " + ds->getModality() + " | " + 
                       ds->getPatientId() + " | " + 
                       ds->getSOPInstanceUID());
        }
    });
    
    solution.protocol().setOnOrderReceived([](std::shared_ptr<IMedicalObject> obj) {
        auto msg = std::dynamic_pointer_cast<HL7Message>(obj);
        if (msg) {
            MB_LOG_INFO("Order: " + msg->getField("OBR", 4) + " | " +
                       "Patient: " + msg->getPatientId() + " | " +
                       "Accession: " + msg->getAccessionNumber().value_or("N/A"));
        }
    });
    
    // Start services
    auto result = solution.start();
    if (!result.success) {
        MB_LOG_CRITICAL("Failed to start: " + result.error);
        return 1;
    }
    
    std::cout << "\n=== Services Started ===\n";
    std::cout << "DICOM SCP listening on port " << config.dicom_port << "\n";
    std::cout << "HL7 MLLP listening on port " << config.hl7_port << "\n";
    std::cout << "\nPress Ctrl+C to stop\n\n";
    
    // Main loop - print stats periodically
    while (solution.isRunning()) {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        
        if (solution.isRunning()) {
            auto stats = solution.getStats();
            MB_LOG_INFO("Stats - Images: " + std::to_string(stats.images_received) +
                       " received, " + std::to_string(stats.images_forwarded) + 
                       " forwarded | HL7: " + std::to_string(stats.hl7_messages_received) +
                       " | Errors: " + std::to_string(stats.errors));
        }
    }
    
    // Cleanup
    g_solution = nullptr;
    medibridge::shutdown();
    
    std::cout << "\nShutdown complete.\n";
    return 0;
}
