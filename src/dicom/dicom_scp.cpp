#include "medibridge/dicom/dicom_scp.hpp"
#include "medibridge/core/logger.hpp"
#include <boost/asio.hpp>
#include <thread>
#include <atomic>
#include <set>

namespace medibridge {

using boost::asio::ip::tcp;

struct DicomSCP::Impl {
    AEConfig config;
    boost::asio::io_context io_context;
    std::unique_ptr<tcp::acceptor> acceptor;
    std::atomic<bool> running{false};
    std::thread server_thread;
    
    std::string storage_directory = "./dicom_storage";
    size_t max_associations = 10;
    std::set<std::string> accepted_transfer_syntaxes;
    std::set<std::string> accepted_sop_classes;
    bool accept_all_sop = false;
    
    bool tls_enabled = false;
    std::string cert_path;
    std::string key_path;
    
    EchoCallback echo_callback;
    StoreCallback store_callback;
    FindCallback find_callback;
    
    void handleClient(tcp::socket socket) {
        try {
            // Read A-ASSOCIATE-RQ
            std::array<uint8_t, 6> header;
            boost::asio::read(socket, boost::asio::buffer(header));
            
            if (header[0] != 0x01) { // Not A-ASSOCIATE-RQ
                MB_LOG_WARN("Invalid PDU received");
                return;
            }
            
            uint32_t length = (header[2] << 24) | (header[3] << 16) | 
                             (header[4] << 8) | header[5];
            
            std::vector<uint8_t> body(length);
            boost::asio::read(socket, boost::asio::buffer(body));
            
            // Parse calling AE title (bytes 10-25 after header)
            std::string calling_ae(body.begin() + 10, body.begin() + 26);
            // Trim spaces
            while (!calling_ae.empty() && calling_ae.back() == ' ') {
                calling_ae.pop_back();
            }
            
            MB_LOG_INFO("Association request from: " + calling_ae);
            
            // Send A-ASSOCIATE-AC (simplified)
            std::vector<uint8_t> assoc_ac;
            assoc_ac.push_back(0x02); // A-ASSOCIATE-AC
            assoc_ac.push_back(0x00);
            // Copy most of the RQ back as AC (simplified)
            uint32_t ac_len = static_cast<uint32_t>(body.size());
            assoc_ac.push_back((ac_len >> 24) & 0xFF);
            assoc_ac.push_back((ac_len >> 16) & 0xFF);
            assoc_ac.push_back((ac_len >> 8) & 0xFF);
            assoc_ac.push_back(ac_len & 0xFF);
            assoc_ac.insert(assoc_ac.end(), body.begin(), body.end());
            
            boost::asio::write(socket, boost::asio::buffer(assoc_ac));
            
            // Handle commands
            while (running) {
                boost::asio::read(socket, boost::asio::buffer(header));
                
                uint8_t pdu_type = header[0];
                length = (header[2] << 24) | (header[3] << 16) | 
                        (header[4] << 8) | header[5];
                
                if (length > 0) {
                    body.resize(length);
                    boost::asio::read(socket, boost::asio::buffer(body));
                }
                
                if (pdu_type == 0x04) { // P-DATA-TF
                    // Parse and handle DIMSE command
                    // Simplified: assume C-ECHO and respond
                    if (echo_callback) {
                        echo_callback(calling_ae);
                    }
                    
                    // Send C-ECHO-RSP (simplified)
                    std::vector<uint8_t> response = {0x04, 0x00, 0x00, 0x00, 0x00, 0x10};
                    response.resize(22, 0x00);
                    boost::asio::write(socket, boost::asio::buffer(response));
                    
                } else if (pdu_type == 0x05) { // A-RELEASE-RQ
                    // Send A-RELEASE-RP
                    std::vector<uint8_t> release_rp = {0x06, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00};
                    boost::asio::write(socket, boost::asio::buffer(release_rp));
                    MB_LOG_INFO("Association released: " + calling_ae);
                    break;
                    
                } else if (pdu_type == 0x07) { // A-ABORT
                    MB_LOG_WARN("Association aborted: " + calling_ae);
                    break;
                }
            }
            
        } catch (const std::exception& e) {
            MB_LOG_ERROR("Client handler error: " + std::string(e.what()));
        }
    }
    
    void serverLoop() {
        while (running) {
            try {
                tcp::socket socket(io_context);
                acceptor->accept(socket);
                
                // Handle in new thread (simplified - production would use thread pool)
                std::thread(&Impl::handleClient, this, std::move(socket)).detach();
                
            } catch (const std::exception& e) {
                if (running) {
                    MB_LOG_ERROR("Accept error: " + std::string(e.what()));
                }
            }
        }
    }
};

DicomSCP::DicomSCP(const AEConfig& config) : pImpl(std::make_unique<Impl>()) {
    pImpl->config = config;
    
    // Default transfer syntaxes
    pImpl->accepted_transfer_syntaxes.insert("1.2.840.10008.1.2");   // Implicit VR LE
    pImpl->accepted_transfer_syntaxes.insert("1.2.840.10008.1.2.1"); // Explicit VR LE
}

DicomSCP::~DicomSCP() {
    stop();
}

void DicomSCP::setEchoCallback(EchoCallback cb) { pImpl->echo_callback = std::move(cb); }
void DicomSCP::setStoreCallback(StoreCallback cb) { pImpl->store_callback = std::move(cb); }
void DicomSCP::setFindCallback(FindCallback cb) { pImpl->find_callback = std::move(cb); }

Result<bool> DicomSCP::start() {
    try {
        pImpl->acceptor = std::make_unique<tcp::acceptor>(
            pImpl->io_context, 
            tcp::endpoint(tcp::v4(), pImpl->config.port)
        );
        
        pImpl->running = true;
        pImpl->server_thread = std::thread(&Impl::serverLoop, pImpl.get());
        
        MB_LOG_INFO("DICOM SCP started on port " + std::to_string(pImpl->config.port) +
                   " AE: " + pImpl->config.ae_title);
        
        return Result<bool>::Ok(true);
        
    } catch (const std::exception& e) {
        return Result<bool>::Fail(e.what());
    }
}

void DicomSCP::stop() {
    if (pImpl->running) {
        pImpl->running = false;
        
        if (pImpl->acceptor) {
            pImpl->acceptor->close();
        }
        
        pImpl->io_context.stop();
        
        if (pImpl->server_thread.joinable()) {
            pImpl->server_thread.join();
        }
        
        MB_LOG_INFO("DICOM SCP stopped");
    }
}

bool DicomSCP::isRunning() const {
    return pImpl->running;
}

void DicomSCP::setStorageDirectory(const std::string& path) {
    pImpl->storage_directory = path;
}

void DicomSCP::setMaxAssociations(size_t max) {
    pImpl->max_associations = max;
}

void DicomSCP::enableTLS(const std::string& cert_path, const std::string& key_path) {
    pImpl->tls_enabled = true;
    pImpl->cert_path = cert_path;
    pImpl->key_path = key_path;
}

void DicomSCP::addAcceptedTransferSyntax(const std::string& ts) {
    pImpl->accepted_transfer_syntaxes.insert(ts);
}

void DicomSCP::clearAcceptedTransferSyntaxes() {
    pImpl->accepted_transfer_syntaxes.clear();
}

void DicomSCP::addAcceptedSOPClass(const std::string& sop_class) {
    pImpl->accepted_sop_classes.insert(sop_class);
}

void DicomSCP::acceptAllSOPClasses() {
    pImpl->accept_all_sop = true;
}

} // namespace medibridge
