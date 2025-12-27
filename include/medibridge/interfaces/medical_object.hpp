#pragma once

#include "medibridge/core/types.hpp"

namespace medibridge {

/**
 * @brief Abstract base class for all medical data objects
 * Provides a unified interface across DICOM, HL7, and FHIR
 */
class IMedicalObject {
public:
    virtual ~IMedicalObject() = default;
    
    // Get unique identifier
    virtual std::string getId() const = 0;
    
    // Get patient ID (normalized across standards)
    virtual std::string getPatientId() const = 0;
    
    // Get accession number
    virtual std::optional<std::string> getAccessionNumber() const = 0;
    
    // Get common metadata in normalized format
    virtual MetadataMap getCommonMetadata() const = 0;
    
    // Serialize to JSON
    virtual std::string toJson() const = 0;
    
    // Get source standard type
    virtual std::string getStandardType() const = 0;
};

/**
 * @brief Interface for message handlers
 */
class IMessageHandler {
public:
    virtual ~IMessageHandler() = default;
    virtual bool canHandle(const IMedicalObject& obj) const = 0;
    virtual Result<bool> handle(std::shared_ptr<IMedicalObject> obj) = 0;
};

/**
 * @brief Interface for protocol mappers (transforms between standards)
 */
class IMapper {
public:
    virtual ~IMapper() = default;
    virtual std::string sourceType() const = 0;
    virtual std::string targetType() const = 0;
    virtual std::shared_ptr<IMedicalObject> map(const IMedicalObject& source) = 0;
};

/**
 * @brief Interface for event handlers
 */
class IEventHandler {
public:
    virtual ~IEventHandler() = default;
    virtual void onAssociationReceived(const std::string& ae_title) {}
    virtual void onImageReceived(const std::string& sop_instance_uid) {}
    virtual void onHL7MessageReceived(const std::string& message_type) {}
    virtual void onError(const std::string& error) {}
};

} // namespace medibridge
