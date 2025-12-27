#pragma once

#include "medibridge/interfaces/medical_object.hpp"
#include <memory>

namespace medibridge {

/**
 * @brief DICOM Dataset wrapper implementing IMedicalObject
 * Designed to wrap DCMTK's DcmDataset or similar
 */
class DicomDataset : public IMedicalObject {
public:
    DicomDataset();
    ~DicomDataset() override;
    
    // IMedicalObject interface
    std::string getId() const override;
    std::string getPatientId() const override;
    std::optional<std::string> getAccessionNumber() const override;
    MetadataMap getCommonMetadata() const override;
    std::string toJson() const override;
    std::string getStandardType() const override { return "DICOM"; }
    
    // DICOM-specific methods
    void setTag(uint16_t group, uint16_t element, const std::string& value);
    std::optional<std::string> getTag(uint16_t group, uint16_t element) const;
    
    // Common DICOM tags shortcuts
    void setPatientName(const std::string& name);
    void setPatientId(const std::string& id);
    void setStudyInstanceUID(const std::string& uid);
    void setSeriesInstanceUID(const std::string& uid);
    void setSOPInstanceUID(const std::string& uid);
    void setSOPClassUID(const std::string& uid);
    void setModality(const std::string& modality);
    void setAccessionNumber(const std::string& accession);
    
    std::string getPatientName() const;
    std::string getStudyInstanceUID() const;
    std::string getSeriesInstanceUID() const;
    std::string getSOPInstanceUID() const;
    std::string getSOPClassUID() const;
    std::string getModality() const;
    
    // Load/Save
    bool loadFromFile(const std::string& filepath);
    bool saveToFile(const std::string& filepath) const;
    
    // Pixel data access
    bool hasPixelData() const;
    std::vector<uint8_t> getPixelData() const;
    void setPixelData(const std::vector<uint8_t>& data);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace medibridge
