#include "medibridge/protocol/unified_protocol.hpp"
#include "medibridge/core/logger.hpp"
#include <fstream>

namespace medibridge {

struct UnifiedProtocol::Impl {
    AEConfig dicom_config;
    HL7Config hl7_config;
    FHIRConfig fhir_config;
    
    std::unique_ptr<DicomSCU> dicom_scu;
    std::unique_ptr<DicomSCP> dicom_scp;
    std::unique_ptr<MLLPHandler> hl7_handler;
    std::unique_ptr<FHIRClient> fhir_client;
    
    MessageCallback on_image_received;
    MessageCallback on_order_received;
    MessageCallback on_patient_update;
    
    // In-memory worklist
    std::vector<DicomDataset> worklist;
    std::mutex worklist_mutex;
};

UnifiedProtocol& UnifiedProtocol::instance() {
    static UnifiedProtocol inst;
    return inst;
}

UnifiedProtocol::UnifiedProtocol() : pImpl(std::make_unique<Impl>()) {
    // Default configurations
    pImpl->dicom_config.ae_title = "MEDIBRIDGE";
    pImpl->dicom_config.port = 11112;
    
    pImpl->hl7_config.listen_port = 2575;
    pImpl->hl7_config.receiving_app = "MEDIBRIDGE";
}

UnifiedProtocol::~UnifiedProtocol() {
    stopAll();
}

void UnifiedProtocol::configure(const AEConfig& dicom_config) {
    pImpl->dicom_config = dicom_config;
    pImpl->dicom_scu = std::make_unique<DicomSCU>(dicom_config);
    pImpl->dicom_scp = std::make_unique<DicomSCP>(dicom_config);
}

void UnifiedProtocol::configure(const HL7Config& hl7_config) {
    pImpl->hl7_config = hl7_config;
    pImpl->hl7_handler = std::make_unique<MLLPHandler>(hl7_config);
}

void UnifiedProtocol::configure(const FHIRConfig& fhir_config) {
    pImpl->fhir_config = fhir_config;
    pImpl->fhir_client = std::make_unique<FHIRClient>(fhir_config);
}

Result<bool> UnifiedProtocol::startDicomServer() {
    if (!pImpl->dicom_scp) {
        pImpl->dicom_scp = std::make_unique<DicomSCP>(pImpl->dicom_config);
    }
    
    // Set up callbacks
    pImpl->dicom_scp->setStoreCallback([this](const DicomDataset& ds, const std::string& ae) {
        MB_LOG_INFO("Image received from " + ae + ": " + ds.getSOPInstanceUID());
        
        if (pImpl->on_image_received) {
            auto obj = std::make_shared<DicomDataset>(ds);
            pImpl->on_image_received(obj);
        }
        
        return true;
    });
    
    pImpl->dicom_scp->setFindCallback([this](const DicomDataset& query, const std::string& ae) {
        MB_LOG_INFO("Worklist query from " + ae);
        
        std::vector<DicomDataset> results;
        std::lock_guard<std::mutex> lock(pImpl->worklist_mutex);
        
        // Filter worklist based on query
        for (const auto& item : pImpl->worklist) {
            results.push_back(item);
        }
        
        return results;
    });
    
    pImpl->dicom_scp->acceptAllSOPClasses();
    return pImpl->dicom_scp->start();
}

Result<bool> UnifiedProtocol::startHL7Server() {
    if (!pImpl->hl7_handler) {
        pImpl->hl7_handler = std::make_unique<MLLPHandler>(pImpl->hl7_config);
    }
    
    pImpl->hl7_handler->setMessageCallback([this](const HL7Message& msg) {
        MB_LOG_INFO("HL7 received: " + msg.getMessageType());
        
        std::string msg_type = msg.getMessageType();
        
        if (msg_type.find("ORM") != std::string::npos) {
            // Order message - add to worklist
            auto mwl = hl7ToWorklist(msg);
            if (mwl) {
                std::lock_guard<std::mutex> lock(pImpl->worklist_mutex);
                pImpl->worklist.push_back(*mwl);
                MB_LOG_INFO("Added order to worklist");
            }
            
            if (pImpl->on_order_received) {
                auto obj = std::make_shared<HL7Message>(msg);
                pImpl->on_order_received(obj);
            }
        } else if (msg_type.find("ADT") != std::string::npos) {
            // Patient update
            if (pImpl->on_patient_update) {
                auto obj = std::make_shared<HL7Message>(msg);
                pImpl->on_patient_update(obj);
            }
        }
        
        return msg.createACK(true);
    });
    
    return pImpl->hl7_handler->startServer();
}

void UnifiedProtocol::stopAll() {
    if (pImpl->dicom_scp) {
        pImpl->dicom_scp->stop();
    }
    if (pImpl->hl7_handler) {
        pImpl->hl7_handler->stopServer();
    }
    MB_LOG_INFO("All services stopped");
}

void UnifiedProtocol::setOnImageReceived(MessageCallback cb) {
    pImpl->on_image_received = std::move(cb);
}

void UnifiedProtocol::setOnOrderReceived(MessageCallback cb) {
    pImpl->on_order_received = std::move(cb);
}

void UnifiedProtocol::setOnPatientUpdate(MessageCallback cb) {
    pImpl->on_patient_update = std::move(cb);
}

Result<bool> UnifiedProtocol::broadcastPatient(const std::string& patient_id, const MetadataMap& data) {
    // Send to FHIR if configured
    if (pImpl->fhir_client) {
        auto patient = FHIRResource::createPatient(patient_id, data.at("name"));
        pImpl->fhir_client->create(patient);
    }
    
    return Result<bool>::Ok(true);
}

Result<bool> UnifiedProtocol::syncOrderToWorklist(const HL7Message& order) {
    auto mwl = hl7ToWorklist(order);
    if (mwl) {
        std::lock_guard<std::mutex> lock(pImpl->worklist_mutex);
        pImpl->worklist.push_back(*mwl);
        return Result<bool>::Ok(true);
    }
    return Result<bool>::Fail("Failed to convert order to worklist");
}

Result<bool> UnifiedProtocol::syncStudyToFHIR(const DicomDataset& dataset) {
    if (!pImpl->fhir_client) {
        return Result<bool>::Fail("FHIR client not configured");
    }
    
    auto study = dicomToImagingStudy(dataset);
    if (study) {
        auto result = pImpl->fhir_client->create(*study);
        return Result<bool>::Ok(result.success);
    }
    
    return Result<bool>::Fail("Failed to convert DICOM to FHIR");
}

Result<std::vector<MetadataMap>> UnifiedProtocol::queryPatient(const std::string& patient_id) {
    std::vector<MetadataMap> results;
    
    // Query FHIR
    if (pImpl->fhir_client) {
        MetadataMap params;
        params["identifier"] = patient_id;
        auto fhir_result = pImpl->fhir_client->search("Patient", params);
        if (fhir_result.success) {
            for (const auto& resource : fhir_result.value) {
                results.push_back(resource.getCommonMetadata());
            }
        }
    }
    
    return Result<std::vector<MetadataMap>>::Ok(std::move(results));
}

DicomSCU& UnifiedProtocol::getDicomClient() {
    if (!pImpl->dicom_scu) {
        pImpl->dicom_scu = std::make_unique<DicomSCU>(pImpl->dicom_config);
    }
    return *pImpl->dicom_scu;
}

DicomSCP& UnifiedProtocol::getDicomServer() {
    if (!pImpl->dicom_scp) {
        pImpl->dicom_scp = std::make_unique<DicomSCP>(pImpl->dicom_config);
    }
    return *pImpl->dicom_scp;
}

MLLPHandler& UnifiedProtocol::getHL7Handler() {
    if (!pImpl->hl7_handler) {
        pImpl->hl7_handler = std::make_unique<MLLPHandler>(pImpl->hl7_config);
    }
    return *pImpl->hl7_handler;
}

FHIRClient& UnifiedProtocol::getFHIRClient() {
    if (!pImpl->fhir_client) {
        pImpl->fhir_client = std::make_unique<FHIRClient>(pImpl->fhir_config);
    }
    return *pImpl->fhir_client;
}

std::shared_ptr<DicomDataset> UnifiedProtocol::hl7ToWorklist(const HL7Message& msg) {
    auto mwl = std::make_shared<DicomDataset>();
    
    auto pid = msg.getPID();
    mwl->setPatientId(pid["patient_id"]);
    mwl->setPatientName(pid["patient_name"]);
    
    auto obr = msg.getOBR();
    mwl->setAccessionNumber(obr["accession_number"]);
    mwl->setModality(obr["modality"]);
    
    // Set scheduled procedure step
    mwl->setTag(0x0040, 0x0001, obr["scheduled_datetime"]); // Scheduled Station AE
    
    return mwl;
}

std::shared_ptr<FHIRResource> UnifiedProtocol::dicomToImagingStudy(const DicomDataset& ds) {
    auto study = std::make_shared<FHIRResource>("ImagingStudy");
    
    study->setString("uid", ds.getStudyInstanceUID());
    study->setString("subject/reference", "Patient/" + ds.getPatientId());
    study->setString("status", "available");
    
    if (auto acc = ds.getAccessionNumber()) {
        study->setString("identifier/0/value", *acc);
    }
    
    study->setString("modality/0/code", ds.getModality());
    
    return study;
}

std::shared_ptr<HL7Message> UnifiedProtocol::fhirToHL7(const FHIRResource& resource) {
    auto msg = std::make_shared<HL7Message>();
    
    msg->addSegment("MSH");
    msg->setField("MSH", 9, "ADT^A01");
    
    msg->addSegment("PID");
    msg->setField("PID", 3, resource.getPatientId());
    
    return msg;
}

// ===== StandardConfig =====

StandardConfig StandardConfig::fromFile(const std::string& path) {
    StandardConfig config;
    
    std::ifstream file(path);
    if (!file.is_open()) {
        MB_LOG_WARN("Config file not found: " + path + ", using defaults");
        return config;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        
        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        
        if (key == "dicom.ae_title") config.dicom_ae_title = value;
        else if (key == "dicom.port") config.dicom_port = static_cast<uint16_t>(std::stoi(value));
        else if (key == "dicom.storage") config.dicom_storage_path = value;
        else if (key == "hl7.port") config.hl7_port = static_cast<uint16_t>(std::stoi(value));
        else if (key == "hl7.app") config.hl7_app_name = value;
        else if (key == "fhir.url") config.fhir_base_url = value;
        else if (key == "fhir.token") config.fhir_auth_token = value;
    }
    
    return config;
}

void StandardConfig::saveToFile(const std::string& path) const {
    std::ofstream file(path);
    
    file << "# MediBridge++ Configuration\n\n";
    file << "[dicom]\n";
    file << "dicom.ae_title=" << dicom_ae_title << "\n";
    file << "dicom.port=" << dicom_port << "\n";
    file << "dicom.storage=" << dicom_storage_path << "\n\n";
    
    file << "[hl7]\n";
    file << "hl7.port=" << hl7_port << "\n";
    file << "hl7.app=" << hl7_app_name << "\n";
    file << "hl7.facility=" << hl7_facility << "\n\n";
    
    file << "[fhir]\n";
    file << "fhir.url=" << fhir_base_url << "\n";
    file << "fhir.token=" << fhir_auth_token << "\n";
}

// ===== StandardPACSSolution =====

struct StandardPACSSolution::Impl {
    StandardConfig config;
    bool running = false;
    Stats stats;
    std::map<std::string, AEConfig> routes;
    
    std::unique_ptr<DicomSCU> forwarder;
};

StandardPACSSolution::StandardPACSSolution(const StandardConfig& config) 
    : pImpl(std::make_unique<Impl>()) {
    pImpl->config = config;
    pImpl->routes = config.pacs_destinations;
    
    // Configure unified protocol
    AEConfig dicom_cfg;
    dicom_cfg.ae_title = config.dicom_ae_title;
    dicom_cfg.port = config.dicom_port;
    UnifiedProtocol::instance().configure(dicom_cfg);
    
    HL7Config hl7_cfg;
    hl7_cfg.listen_port = config.hl7_port;
    hl7_cfg.receiving_app = config.hl7_app_name;
    hl7_cfg.receiving_facility = config.hl7_facility;
    UnifiedProtocol::instance().configure(hl7_cfg);
    
    if (!config.fhir_base_url.empty()) {
        FHIRConfig fhir_cfg;
        fhir_cfg.base_url = config.fhir_base_url;
        fhir_cfg.auth_token = config.fhir_auth_token;
        UnifiedProtocol::instance().configure(fhir_cfg);
    }
}

StandardPACSSolution::~StandardPACSSolution() {
    stop();
}

Result<bool> StandardPACSSolution::start() {
    auto& protocol = UnifiedProtocol::instance();
    
    // Set up image forwarding
    if (pImpl->config.enable_forwarding) {
        protocol.setOnImageReceived([this](std::shared_ptr<IMedicalObject> obj) {
            auto ds = std::dynamic_pointer_cast<DicomDataset>(obj);
            if (!ds) return;
            
            pImpl->stats.images_received++;
            
            std::string modality = ds->getModality();
            
            // Find destination
            AEConfig dest;
            auto it = pImpl->routes.find(modality);
            if (it != pImpl->routes.end()) {
                dest = it->second;
            } else if (pImpl->routes.count("DEFAULT")) {
                dest = pImpl->routes["DEFAULT"];
            } else {
                return; // No destination
            }
            
            // Forward
            if (!pImpl->forwarder) {
                AEConfig local;
                local.ae_title = pImpl->config.dicom_ae_title;
                pImpl->forwarder = std::make_unique<DicomSCU>(local);
            }
            
            pImpl->forwarder->setRemotePeer(dest);
            auto result = pImpl->forwarder->store(*ds);
            
            if (result.success) {
                pImpl->stats.images_forwarded++;
                MB_LOG_INFO("Forwarded to " + dest.ae_title);
            } else {
                pImpl->stats.errors++;
                MB_LOG_ERROR("Forward failed: " + result.error);
            }
        });
    }
    
    // Track HL7 messages
    protocol.setOnOrderReceived([this](std::shared_ptr<IMedicalObject>) {
        pImpl->stats.hl7_messages_received++;
    });
    
    // Start servers
    if (pImpl->config.enable_storage || pImpl->config.enable_worklist) {
        auto result = protocol.startDicomServer();
        if (!result.success) {
            return result;
        }
    }
    
    auto hl7_result = protocol.startHL7Server();
    if (!hl7_result.success) {
        return hl7_result;
    }
    
    pImpl->running = true;
    MB_LOG_INFO("Standard PACS Solution started");
    
    return Result<bool>::Ok(true);
}

void StandardPACSSolution::stop() {
    if (pImpl->running) {
        UnifiedProtocol::instance().stopAll();
        pImpl->running = false;
        MB_LOG_INFO("Standard PACS Solution stopped");
    }
}

bool StandardPACSSolution::isRunning() const {
    return pImpl->running;
}

void StandardPACSSolution::addRoute(const std::string& modality, const AEConfig& destination) {
    pImpl->routes[modality] = destination;
}

StandardPACSSolution::Stats StandardPACSSolution::getStats() const {
    return pImpl->stats;
}

UnifiedProtocol& StandardPACSSolution::protocol() {
    return UnifiedProtocol::instance();
}

} // namespace medibridge
