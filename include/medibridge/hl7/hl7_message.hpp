#pragma once

#include "medibridge/interfaces/medical_object.hpp"
#include <vector>

namespace medibridge {

/**
 * @brief HL7 v2.x Message parser and builder
 */
class HL7Message : public IMedicalObject {
public:
    HL7Message();
    explicit HL7Message(const std::string& raw_message);
    ~HL7Message() override;
    
    // IMedicalObject interface
    std::string getId() const override;
    std::string getPatientId() const override;
    std::optional<std::string> getAccessionNumber() const override;
    MetadataMap getCommonMetadata() const override;
    std::string toJson() const override;
    std::string getStandardType() const override { return "HL7v2"; }
    
    // Parse raw HL7 message
    bool parse(const std::string& raw_message);
    
    // Build raw HL7 message
    std::string build() const;
    
    // Message header (MSH) accessors
    std::string getMessageType() const;        // MSH-9
    std::string getMessageControlId() const;   // MSH-10
    std::string getSendingApplication() const; // MSH-3
    std::string getSendingFacility() const;    // MSH-4
    std::string getReceivingApplication() const; // MSH-5
    std::string getReceivingFacility() const;    // MSH-6
    std::string getMessageDateTime() const;    // MSH-7
    
    // Segment accessors
    bool hasSegment(const std::string& segment_id) const;
    std::string getField(const std::string& segment_id, int field_index) const;
    std::string getComponent(const std::string& segment_id, int field_index, int component_index) const;
    
    // Get all instances of a repeating segment
    std::vector<MetadataMap> getSegments(const std::string& segment_id) const;
    
    // Common segment shortcuts
    MetadataMap getPID() const;  // Patient Identification
    MetadataMap getPV1() const;  // Patient Visit
    MetadataMap getOBR() const;  // Observation Request
    MetadataMap getORC() const;  // Common Order
    
    // Builder methods
    void setMessageType(const std::string& type, const std::string& event);
    void setField(const std::string& segment_id, int field_index, const std::string& value);
    void addSegment(const std::string& segment_id);
    
    // Generate ACK response
    HL7Message createACK(bool accept, const std::string& error_msg = "") const;
    
    // Validation
    bool isValid() const;
    std::string getValidationError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
