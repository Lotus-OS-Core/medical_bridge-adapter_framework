#pragma once

#include "medibridge/interfaces/medical_object.hpp"

namespace medibridge {

/**
 * @brief FHIR Resource wrapper implementing IMedicalObject
 */
class FHIRResource : public IMedicalObject {
public:
    FHIRResource();
    explicit FHIRResource(const std::string& resource_type);
    explicit FHIRResource(const std::string& json_string, bool parse);
    ~FHIRResource() override;
    
    // IMedicalObject interface
    std::string getId() const override;
    std::string getPatientId() const override;
    std::optional<std::string> getAccessionNumber() const override;
    MetadataMap getCommonMetadata() const override;
    std::string toJson() const override;
    std::string getStandardType() const override { return "FHIR"; }
    
    // FHIR-specific methods
    std::string getResourceType() const;
    void setResourceType(const std::string& type);
    
    // JSON path accessors (using JSONPointer-like syntax)
    std::optional<std::string> getString(const std::string& path) const;
    std::optional<int> getInt(const std::string& path) const;
    std::optional<bool> getBool(const std::string& path) const;
    
    // Setters
    void setString(const std::string& path, const std::string& value);
    void setInt(const std::string& path, int value);
    void setBool(const std::string& path, bool value);
    void setArray(const std::string& path, const std::vector<std::string>& values);
    
    // Common resource builders
    static FHIRResource createPatient(const std::string& id, const std::string& name);
    static FHIRResource createImagingStudy(const std::string& patient_ref, const std::string& study_uid);
    static FHIRResource createServiceRequest(const std::string& patient_ref, const std::string& code);
    
    // Parse from JSON
    bool parseJson(const std::string& json);
    
    // Validation
    bool isValid() const;
    std::string getValidationError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
