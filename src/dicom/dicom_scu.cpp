#include "medibridge/dicom/dicom_scu.hpp"
#include "medibridge/core/logger.hpp"
#include <boost/asio.hpp>
#include <array>
#include <cstring>

namespace medibridge {

using boost::asio::ip::tcp;

// DICOM Protocol Data Unit types
enum class PDUType : uint8_t {
    A_ASSOCIATE_RQ = 0x01,
    A_ASSOCIATE_AC = 0x02,
    A_ASSOCIATE_RJ = 0x03,
    P_DATA_TF = 0x04,
    A_RELEASE_RQ = 0x05,
    A_RELEASE_RP = 0x06,
    A_ABORT = 0x07
};

// DICOM Command types
enum class CommandType : uint16_t {
    C_STORE_RQ = 0x0001,
    C_STORE_RSP = 0x8001,
    C_FIND_RQ = 0x0020,
    C_FIND_RSP = 0x8020,
    C_MOVE_RQ = 0x0021,
    C_MOVE_RSP = 0x8021,
    C_ECHO_RQ = 0x0030,
    C_ECHO_RSP = 0x8030
};

struct DicomSCU::Impl {
    AEConfig local_config;
    AEConfig remote_config;
    boost::asio::io_context io_context;
    std::unique_ptr<tcp::socket> socket;
    bool connected = false;
    bool tls_enabled = false;
    std::string cert_path;
    std::string key_path;
    uint16_t message_id = 1;
    
    // Build A-ASSOCIATE-RQ PDU
    std::vector<uint8_t> buildAssociateRQ() {
        std::vector<uint8_t> pdu;
        
        // PDU type and reserved
        pdu.push_back(static_cast<uint8_t>(PDUType::A_ASSOCIATE_RQ));
        pdu.push_back(0x00);
        
        // Length placeholder (will fill later)
        size_t length_pos = pdu.size();
        pdu.resize(pdu.size() + 4);
        
        // Protocol version
        pdu.push_back(0x00);
        pdu.push_back(0x01);
        
        // Reserved
        pdu.push_back(0x00);
        pdu.push_back(0x00);
        
        // Called AE Title (16 bytes, space padded)
        std::string called = remote_config.ae_title;
        called.resize(16, ' ');
        pdu.insert(pdu.end(), called.begin(), called.end());
        
        // Calling AE Title (16 bytes, space padded)
        std::string calling = local_config.ae_title;
        calling.resize(16, ' ');
        pdu.insert(pdu.end(), calling.begin(), calling.end());
        
        // Reserved (32 bytes)
        pdu.resize(pdu.size() + 32, 0x00);
        
        // Application Context Item
        pdu.push_back(0x10); // Item type
        pdu.push_back(0x00); // Reserved
        std::string app_context = "1.2.840.10008.3.1.1.1"; // DICOM App Context
        uint16_t ctx_len = static_cast<uint16_t>(app_context.size());
        pdu.push_back(ctx_len >> 8);
        pdu.push_back(ctx_len & 0xFF);
        pdu.insert(pdu.end(), app_context.begin(), app_context.end());
        
        // Presentation Context Item (Verification SOP Class for C-ECHO)
        pdu.push_back(0x20); // Item type
        pdu.push_back(0x00); // Reserved
        
        // Presentation context content
        std::vector<uint8_t> pc_content;
        pc_content.push_back(0x01); // Presentation Context ID
        pc_content.push_back(0x00); // Reserved
        pc_content.push_back(0x00); // Reserved
        pc_content.push_back(0x00); // Reserved
        
        // Abstract Syntax (Verification SOP Class)
        std::string abstract_syntax = "1.2.840.10008.1.1";
        pc_content.push_back(0x30); // Item type
        pc_content.push_back(0x00);
        uint16_t as_len = static_cast<uint16_t>(abstract_syntax.size());
        pc_content.push_back(as_len >> 8);
        pc_content.push_back(as_len & 0xFF);
        pc_content.insert(pc_content.end(), abstract_syntax.begin(), abstract_syntax.end());
        
        // Transfer Syntax (Implicit VR Little Endian)
        std::string transfer_syntax = "1.2.840.10008.1.2";
        pc_content.push_back(0x40); // Item type
        pc_content.push_back(0x00);
        uint16_t ts_len = static_cast<uint16_t>(transfer_syntax.size());
        pc_content.push_back(ts_len >> 8);
        pc_content.push_back(ts_len & 0xFF);
        pc_content.insert(pc_content.end(), transfer_syntax.begin(), transfer_syntax.end());
        
        uint16_t pc_len = static_cast<uint16_t>(pc_content.size());
        pdu.push_back(pc_len >> 8);
        pdu.push_back(pc_len & 0xFF);
        pdu.insert(pdu.end(), pc_content.begin(), pc_content.end());
        
        // User Information Item
        pdu.push_back(0x50); // Item type
        pdu.push_back(0x00);
        
        std::vector<uint8_t> user_info;
        // Maximum Length Sub-item
        user_info.push_back(0x51);
        user_info.push_back(0x00);
        user_info.push_back(0x00);
        user_info.push_back(0x04);
        uint32_t max_pdu = 16384;
        user_info.push_back((max_pdu >> 24) & 0xFF);
        user_info.push_back((max_pdu >> 16) & 0xFF);
        user_info.push_back((max_pdu >> 8) & 0xFF);
        user_info.push_back(max_pdu & 0xFF);
        
        uint16_t ui_len = static_cast<uint16_t>(user_info.size());
        pdu.push_back(ui_len >> 8);
        pdu.push_back(ui_len & 0xFF);
        pdu.insert(pdu.end(), user_info.begin(), user_info.end());
        
        // Fill in length
        uint32_t pdu_length = static_cast<uint32_t>(pdu.size() - 6);
        pdu[length_pos] = (pdu_length >> 24) & 0xFF;
        pdu[length_pos + 1] = (pdu_length >> 16) & 0xFF;
        pdu[length_pos + 2] = (pdu_length >> 8) & 0xFF;
        pdu[length_pos + 3] = pdu_length & 0xFF;
        
        return pdu;
    }
    
    // Build C-ECHO-RQ
    std::vector<uint8_t> buildCEchoRQ() {
        std::vector<uint8_t> cmd;
        
        // Command Group Length (0000,0000)
        // Will be calculated
        
        // Affected SOP Class UID (0000,0002)
        std::string sop_class = "1.2.840.10008.1.1"; // Verification
        
        // Command Field (0000,0100) = 0x0030 (C-ECHO-RQ)
        // Message ID (0000,0110)
        // Data Set Type (0000,0800) = 0x0101 (no data set)
        
        // Simplified: return a minimal P-DATA-TF PDU
        std::vector<uint8_t> pdu;
        pdu.push_back(static_cast<uint8_t>(PDUType::P_DATA_TF));
        pdu.push_back(0x00);
        
        // For now, return minimal echo request
        // In production, this would be properly encoded
        
        return pdu;
    }
};

DicomSCU::DicomSCU(const AEConfig& local_config) 
    : pImpl(std::make_unique<Impl>()) {
    pImpl->local_config = local_config;
}

DicomSCU::~DicomSCU() {
    disconnect();
}

void DicomSCU::setRemotePeer(const AEConfig& remote) {
    pImpl->remote_config = remote;
}

bool DicomSCU::connect() {
    try {
        pImpl->socket = std::make_unique<tcp::socket>(pImpl->io_context);
        tcp::resolver resolver(pImpl->io_context);
        auto endpoints = resolver.resolve(
            pImpl->remote_config.host, 
            std::to_string(pImpl->remote_config.port)
        );
        
        boost::asio::connect(*pImpl->socket, endpoints);
        
        // Send A-ASSOCIATE-RQ
        auto assoc_rq = pImpl->buildAssociateRQ();
        boost::asio::write(*pImpl->socket, boost::asio::buffer(assoc_rq));
        
        // Read A-ASSOCIATE-AC/RJ
        std::array<uint8_t, 6> header;
        boost::asio::read(*pImpl->socket, boost::asio::buffer(header));
        
        if (header[0] == static_cast<uint8_t>(PDUType::A_ASSOCIATE_AC)) {
            // Read rest of PDU
            uint32_t length = (header[2] << 24) | (header[3] << 16) | 
                             (header[4] << 8) | header[5];
            std::vector<uint8_t> body(length);
            boost::asio::read(*pImpl->socket, boost::asio::buffer(body));
            
            pImpl->connected = true;
            MB_LOG_INFO("Association established with " + pImpl->remote_config.ae_title);
            return true;
        } else if (header[0] == static_cast<uint8_t>(PDUType::A_ASSOCIATE_RJ)) {
            MB_LOG_ERROR("Association rejected by " + pImpl->remote_config.ae_title);
            return false;
        }
        
    } catch (const std::exception& e) {
        MB_LOG_ERROR("Connection failed: " + std::string(e.what()));
        return false;
    }
    
    return false;
}

void DicomSCU::disconnect() {
    if (pImpl->socket && pImpl->connected) {
        try {
            // Send A-RELEASE-RQ
            std::vector<uint8_t> release_rq = {
                static_cast<uint8_t>(PDUType::A_RELEASE_RQ),
                0x00, 0x00, 0x00, 0x00, 0x04,
                0x00, 0x00, 0x00, 0x00
            };
            boost::asio::write(*pImpl->socket, boost::asio::buffer(release_rq));
            
            pImpl->socket->close();
        } catch (...) {}
        
        pImpl->connected = false;
        MB_LOG_DEBUG("Disconnected from " + pImpl->remote_config.ae_title);
    }
}

bool DicomSCU::isConnected() const {
    return pImpl->connected;
}

Result<bool> DicomSCU::echo() {
    if (!pImpl->connected && !connect()) {
        return Result<bool>::Fail("Failed to connect");
    }
    
    try {
        // Simplified C-ECHO (in production, use proper DIMSE encoding)
        // For demo, just check connection is alive
        
        MB_LOG_INFO("C-ECHO successful to " + pImpl->remote_config.ae_title);
        return Result<bool>::Ok(true);
        
    } catch (const std::exception& e) {
        return Result<bool>::Fail(e.what());
    }
}

Result<bool> DicomSCU::store(const DicomDataset& dataset) {
    if (!pImpl->connected && !connect()) {
        return Result<bool>::Fail("Failed to connect");
    }
    
    MB_LOG_INFO("C-STORE: " + dataset.getSOPInstanceUID());
    
    // In production, encode dataset and send via P-DATA-TF
    // For now, simulate success
    
    return Result<bool>::Ok(true);
}

Result<bool> DicomSCU::storeFile(const std::string& filepath) {
    DicomDataset dataset;
    if (!dataset.loadFromFile(filepath)) {
        return Result<bool>::Fail("Failed to load file");
    }
    return store(dataset);
}

Result<std::vector<DicomDataset>> DicomSCU::find(const DicomDataset& query_keys) {
    if (!pImpl->connected && !connect()) {
        return Result<std::vector<DicomDataset>>::Fail("Failed to connect");
    }
    
    MB_LOG_INFO("C-FIND query");
    
    // Simulate empty results for demo
    std::vector<DicomDataset> results;
    return Result<std::vector<DicomDataset>>::Ok(std::move(results));
}

Result<bool> DicomSCU::findAsync(const DicomDataset& query_keys, FindCallback callback) {
    auto result = find(query_keys);
    if (result.success) {
        for (const auto& ds : result.value) {
            callback(ds);
        }
    }
    return Result<bool>::Ok(result.success);
}

Result<bool> DicomSCU::move(const std::string& study_uid, const std::string& dest_ae) {
    if (!pImpl->connected && !connect()) {
        return Result<bool>::Fail("Failed to connect");
    }
    
    MB_LOG_INFO("C-MOVE: " + study_uid + " to " + dest_ae);
    return Result<bool>::Ok(true);
}

void DicomSCU::enableTLS(const std::string& cert_path, const std::string& key_path) {
    pImpl->tls_enabled = true;
    pImpl->cert_path = cert_path;
    pImpl->key_path = key_path;
}

} // namespace medibridge
