#include "medibridge/hl7/hl7_message.hpp"
#include "medibridge/core/logger.hpp"
#include <sstream>
#include <vector>
#include <chrono>
#include <iomanip>
#include <algorithm>

namespace medibridge {

struct HL7Message::Impl {
    std::vector<std::vector<std::vector<std::string>>> segments;
    std::vector<std::string> segment_names;
    
    char field_sep = '|';
    char component_sep = '^';
    char repeat_sep = '~';
    char escape_char = '\\';
    char subcomponent_sep = '&';
    
    std::string validation_error;
    
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&time), "%Y%m%d%H%M%S");
        return ss.str();
    }
    
    int getSegmentIndex(const std::string& seg_id) const {
        for (size_t i = 0; i < segment_names.size(); ++i) {
            if (segment_names[i] == seg_id) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

HL7Message::HL7Message() : pImpl(std::make_unique<Impl>()) {}

HL7Message::HL7Message(const std::string& raw_message) : HL7Message() {
    parse(raw_message);
}

HL7Message::~HL7Message() = default;

bool HL7Message::parse(const std::string& raw_message) {
    pImpl->segments.clear();
    pImpl->segment_names.clear();
    
    if (raw_message.empty()) {
        pImpl->validation_error = "Empty message";
        return false;
    }
    
    // Check for MSH
    if (raw_message.substr(0, 3) != "MSH") {
        pImpl->validation_error = "Message must start with MSH";
        return false;
    }
    
    // Get encoding characters from MSH
    if (raw_message.size() > 8) {
        pImpl->field_sep = raw_message[3];
        pImpl->component_sep = raw_message[4];
        pImpl->repeat_sep = raw_message[5];
        pImpl->escape_char = raw_message[6];
        pImpl->subcomponent_sep = raw_message[7];
    }
    
    // Split into segments (by \r or \n)
    std::istringstream stream(raw_message);
    std::string line;
    
    while (std::getline(stream, line)) {
        // Remove \r if present
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        
        if (line.empty()) continue;
        
        // Split segment into fields
        std::vector<std::vector<std::string>> fields;
        std::istringstream field_stream(line);
        std::string field;
        
        // First field is segment name
        std::getline(field_stream, field, pImpl->field_sep);
        pImpl->segment_names.push_back(field);
        
        // For MSH, add encoding chars as field 1
        if (field == "MSH") {
            std::vector<std::string> enc_field;
            enc_field.push_back(std::string(1, pImpl->component_sep) +
                               std::string(1, pImpl->repeat_sep) +
                               std::string(1, pImpl->escape_char) +
                               std::string(1, pImpl->subcomponent_sep));
            fields.push_back(enc_field);
        }
        
        // Parse remaining fields
        while (std::getline(field_stream, field, pImpl->field_sep)) {
            // Split field into components
            std::vector<std::string> components;
            std::istringstream comp_stream(field);
            std::string component;
            
            while (std::getline(comp_stream, component, pImpl->component_sep)) {
                components.push_back(component);
            }
            
            if (components.empty()) {
                components.push_back("");
            }
            
            fields.push_back(components);
        }
        
        pImpl->segments.push_back(fields);
    }
    
    pImpl->validation_error.clear();
    return true;
}

std::string HL7Message::build() const {
    std::ostringstream ss;
    
    for (size_t seg_idx = 0; seg_idx < pImpl->segments.size(); ++seg_idx) {
        ss << pImpl->segment_names[seg_idx];
        
        const auto& fields = pImpl->segments[seg_idx];
        for (size_t f_idx = 0; f_idx < fields.size(); ++f_idx) {
            // Skip encoding chars for MSH (already in segment name area)
            if (pImpl->segment_names[seg_idx] == "MSH" && f_idx == 0) {
                ss << pImpl->field_sep << fields[f_idx][0];
                continue;
            }
            
            ss << pImpl->field_sep;
            
            const auto& components = fields[f_idx];
            for (size_t c_idx = 0; c_idx < components.size(); ++c_idx) {
                if (c_idx > 0) ss << pImpl->component_sep;
                ss << components[c_idx];
            }
        }
        
        ss << "\r";
    }
    
    return ss.str();
}

std::string HL7Message::getId() const {
    return getMessageControlId();
}

std::string HL7Message::getPatientId() const {
    return getField("PID", 3);
}

std::optional<std::string> HL7Message::getAccessionNumber() const {
    std::string acc = getField("OBR", 18);
    if (acc.empty()) {
        return std::nullopt;
    }
    return acc;
}

MetadataMap HL7Message::getCommonMetadata() const {
    MetadataMap meta;
    meta["message_type"] = getMessageType();
    meta["message_control_id"] = getMessageControlId();
    meta["patient_id"] = getPatientId();
    if (auto acc = getAccessionNumber()) {
        meta["accession_number"] = *acc;
    }
    return meta;
}

std::string HL7Message::toJson() const {
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"resourceType\": \"HL7Message\",\n";
    ss << "  \"messageType\": \"" << getMessageType() << "\",\n";
    ss << "  \"controlId\": \"" << getMessageControlId() << "\",\n";
    ss << "  \"patientId\": \"" << getPatientId() << "\"\n";
    ss << "}";
    return ss.str();
}

// MSH accessors
std::string HL7Message::getMessageType() const { return getField("MSH", 9); }
std::string HL7Message::getMessageControlId() const { return getField("MSH", 10); }
std::string HL7Message::getSendingApplication() const { return getField("MSH", 3); }
std::string HL7Message::getSendingFacility() const { return getField("MSH", 4); }
std::string HL7Message::getReceivingApplication() const { return getField("MSH", 5); }
std::string HL7Message::getReceivingFacility() const { return getField("MSH", 6); }
std::string HL7Message::getMessageDateTime() const { return getField("MSH", 7); }

bool HL7Message::hasSegment(const std::string& segment_id) const {
    return pImpl->getSegmentIndex(segment_id) >= 0;
}

std::string HL7Message::getField(const std::string& segment_id, int field_index) const {
    int seg_idx = pImpl->getSegmentIndex(segment_id);
    if (seg_idx < 0) return "";
    
    // Adjust for MSH special handling
    int actual_idx = (segment_id == "MSH") ? field_index - 1 : field_index;
    
    if (actual_idx < 0 || actual_idx >= static_cast<int>(pImpl->segments[seg_idx].size())) {
        return "";
    }
    
    const auto& components = pImpl->segments[seg_idx][actual_idx];
    if (components.empty()) return "";
    
    // Return first component
    return components[0];
}

std::string HL7Message::getComponent(const std::string& segment_id, int field_index, int component_index) const {
    int seg_idx = pImpl->getSegmentIndex(segment_id);
    if (seg_idx < 0) return "";
    
    int actual_idx = (segment_id == "MSH") ? field_index - 1 : field_index;
    
    if (actual_idx < 0 || actual_idx >= static_cast<int>(pImpl->segments[seg_idx].size())) {
        return "";
    }
    
    const auto& components = pImpl->segments[seg_idx][actual_idx];
    if (component_index < 1 || component_index > static_cast<int>(components.size())) {
        return "";
    }
    
    return components[component_index - 1];
}

MetadataMap HL7Message::getPID() const {
    MetadataMap pid;
    pid["patient_id"] = getField("PID", 3);
    pid["patient_name"] = getField("PID", 5);
    pid["dob"] = getField("PID", 7);
    pid["sex"] = getField("PID", 8);
    pid["address"] = getField("PID", 11);
    return pid;
}

MetadataMap HL7Message::getPV1() const {
    MetadataMap pv1;
    pv1["patient_class"] = getField("PV1", 2);
    pv1["assigned_location"] = getField("PV1", 3);
    pv1["attending_doctor"] = getField("PV1", 7);
    pv1["visit_number"] = getField("PV1", 19);
    return pv1;
}

MetadataMap HL7Message::getOBR() const {
    MetadataMap obr;
    obr["placer_order"] = getField("OBR", 2);
    obr["filler_order"] = getField("OBR", 3);
    obr["universal_service_id"] = getField("OBR", 4);
    obr["requested_datetime"] = getField("OBR", 6);
    obr["accession_number"] = getField("OBR", 18);
    obr["modality"] = getComponent("OBR", 4, 1);
    return obr;
}

MetadataMap HL7Message::getORC() const {
    MetadataMap orc;
    orc["order_control"] = getField("ORC", 1);
    orc["placer_order"] = getField("ORC", 2);
    orc["filler_order"] = getField("ORC", 3);
    orc["order_status"] = getField("ORC", 5);
    return orc;
}

void HL7Message::setMessageType(const std::string& type, const std::string& event) {
    setField("MSH", 9, type + pImpl->component_sep + event);
}

void HL7Message::setField(const std::string& segment_id, int field_index, const std::string& value) {
    int seg_idx = pImpl->getSegmentIndex(segment_id);
    if (seg_idx < 0) {
        addSegment(segment_id);
        seg_idx = static_cast<int>(pImpl->segments.size()) - 1;
    }
    
    int actual_idx = (segment_id == "MSH") ? field_index - 1 : field_index;
    
    // Ensure we have enough fields
    while (static_cast<int>(pImpl->segments[seg_idx].size()) <= actual_idx) {
        pImpl->segments[seg_idx].push_back({""});
    }
    
    pImpl->segments[seg_idx][actual_idx] = {value};
}

void HL7Message::addSegment(const std::string& segment_id) {
    pImpl->segment_names.push_back(segment_id);
    pImpl->segments.push_back({});
}

HL7Message HL7Message::createACK(bool accept, const std::string& error_msg) const {
    HL7Message ack;
    
    ack.addSegment("MSH");
    ack.setField("MSH", 1, std::string(1, pImpl->field_sep));
    ack.setField("MSH", 2, std::string(1, pImpl->component_sep) + 
                          std::string(1, pImpl->repeat_sep) +
                          std::string(1, pImpl->escape_char) +
                          std::string(1, pImpl->subcomponent_sep));
    ack.setField("MSH", 3, getReceivingApplication());
    ack.setField("MSH", 4, getReceivingFacility());
    ack.setField("MSH", 5, getSendingApplication());
    ack.setField("MSH", 6, getSendingFacility());
    ack.setField("MSH", 7, pImpl->getCurrentTimestamp());
    ack.setField("MSH", 9, "ACK");
    ack.setField("MSH", 10, getMessageControlId() + "_ACK");
    ack.setField("MSH", 11, "P");
    ack.setField("MSH", 12, "2.5");
    
    ack.addSegment("MSA");
    ack.setField("MSA", 1, accept ? "AA" : "AE");
    ack.setField("MSA", 2, getMessageControlId());
    if (!accept && !error_msg.empty()) {
        ack.setField("MSA", 3, error_msg);
    }
    
    return ack;
}

bool HL7Message::isValid() const {
    return pImpl->validation_error.empty() && hasSegment("MSH");
}

std::string HL7Message::getValidationError() const {
    return pImpl->validation_error;
}

} // namespace medibridge
