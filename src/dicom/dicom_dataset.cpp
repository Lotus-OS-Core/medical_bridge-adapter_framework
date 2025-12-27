#include "medibridge/dicom/dicom_dataset.hpp"
#include "medibridge/core/logger.hpp"
#include <map>
#include <sstream>
#include <fstream>
#include <iomanip>

namespace medibridge {

// DICOM Tag structure
struct DicomTag {
    uint16_t group;
    uint16_t element;
    
    bool operator<(const DicomTag& other) const {
        if (group != other.group) return group < other.group;
        return element < other.element;
    }
};

struct DicomDataset::Impl {
    std::map<DicomTag, std::string> tags;
    std::vector<uint8_t> pixel_data;
    
    // Common tag constants
    static constexpr DicomTag TAG_PATIENT_NAME = {0x0010, 0x0010};
    static constexpr DicomTag TAG_PATIENT_ID = {0x0010, 0x0020};
    static constexpr DicomTag TAG_STUDY_UID = {0x0020, 0x000D};
    static constexpr DicomTag TAG_SERIES_UID = {0x0020, 0x000E};
    static constexpr DicomTag TAG_SOP_INSTANCE_UID = {0x0008, 0x0018};
    static constexpr DicomTag TAG_SOP_CLASS_UID = {0x0008, 0x0016};
    static constexpr DicomTag TAG_MODALITY = {0x0008, 0x0060};
    static constexpr DicomTag TAG_ACCESSION = {0x0008, 0x0050};
    static constexpr DicomTag TAG_PIXEL_DATA = {0x7FE0, 0x0010};
};

DicomDataset::DicomDataset() : pImpl(std::make_unique<Impl>()) {}
DicomDataset::~DicomDataset() = default;

std::string DicomDataset::getId() const {
    return getSOPInstanceUID();
}

std::string DicomDataset::getPatientId() const {
    return getTag(0x0010, 0x0020).value_or("");
}

std::optional<std::string> DicomDataset::getAccessionNumber() const {
    return getTag(0x0008, 0x0050);
}

MetadataMap DicomDataset::getCommonMetadata() const {
    MetadataMap meta;
    meta["patient_id"] = getPatientId();
    meta["patient_name"] = getPatientName();
    meta["study_uid"] = getStudyInstanceUID();
    meta["series_uid"] = getSeriesInstanceUID();
    meta["sop_instance_uid"] = getSOPInstanceUID();
    meta["modality"] = getModality();
    if (auto acc = getAccessionNumber()) {
        meta["accession_number"] = *acc;
    }
    return meta;
}

std::string DicomDataset::toJson() const {
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"resourceType\": \"DicomDataset\",\n";
    ss << "  \"patientId\": \"" << getPatientId() << "\",\n";
    ss << "  \"patientName\": \"" << getPatientName() << "\",\n";
    ss << "  \"studyInstanceUID\": \"" << getStudyInstanceUID() << "\",\n";
    ss << "  \"seriesInstanceUID\": \"" << getSeriesInstanceUID() << "\",\n";
    ss << "  \"sopInstanceUID\": \"" << getSOPInstanceUID() << "\",\n";
    ss << "  \"sopClassUID\": \"" << getSOPClassUID() << "\",\n";
    ss << "  \"modality\": \"" << getModality() << "\",\n";
    ss << "  \"accessionNumber\": \"" << getAccessionNumber().value_or("") << "\"\n";
    ss << "}";
    return ss.str();
}

void DicomDataset::setTag(uint16_t group, uint16_t element, const std::string& value) {
    pImpl->tags[{group, element}] = value;
}

std::optional<std::string> DicomDataset::getTag(uint16_t group, uint16_t element) const {
    auto it = pImpl->tags.find({group, element});
    if (it != pImpl->tags.end()) {
        return it->second;
    }
    return std::nullopt;
}

// Convenience setters
void DicomDataset::setPatientName(const std::string& name) { setTag(0x0010, 0x0010, name); }
void DicomDataset::setPatientId(const std::string& id) { setTag(0x0010, 0x0020, id); }
void DicomDataset::setStudyInstanceUID(const std::string& uid) { setTag(0x0020, 0x000D, uid); }
void DicomDataset::setSeriesInstanceUID(const std::string& uid) { setTag(0x0020, 0x000E, uid); }
void DicomDataset::setSOPInstanceUID(const std::string& uid) { setTag(0x0008, 0x0018, uid); }
void DicomDataset::setSOPClassUID(const std::string& uid) { setTag(0x0008, 0x0016, uid); }
void DicomDataset::setModality(const std::string& modality) { setTag(0x0008, 0x0060, modality); }
void DicomDataset::setAccessionNumber(const std::string& acc) { setTag(0x0008, 0x0050, acc); }

// Convenience getters
std::string DicomDataset::getPatientName() const { return getTag(0x0010, 0x0010).value_or(""); }
std::string DicomDataset::getStudyInstanceUID() const { return getTag(0x0020, 0x000D).value_or(""); }
std::string DicomDataset::getSeriesInstanceUID() const { return getTag(0x0020, 0x000E).value_or(""); }
std::string DicomDataset::getSOPInstanceUID() const { return getTag(0x0008, 0x0018).value_or(""); }
std::string DicomDataset::getSOPClassUID() const { return getTag(0x0008, 0x0016).value_or(""); }
std::string DicomDataset::getModality() const { return getTag(0x0008, 0x0060).value_or(""); }

bool DicomDataset::loadFromFile(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        MB_LOG_ERROR("Cannot open DICOM file: " + filepath);
        return false;
    }
    
    // Skip 128-byte preamble
    file.seekg(128);
    
    // Check DICM magic
    char magic[4];
    file.read(magic, 4);
    if (std::string(magic, 4) != "DICM") {
        MB_LOG_ERROR("Invalid DICOM file: " + filepath);
        return false;
    }
    
    // Simple tag parser (Explicit VR Little Endian)
    while (file.good()) {
        uint16_t group, element;
        file.read(reinterpret_cast<char*>(&group), 2);
        file.read(reinterpret_cast<char*>(&element), 2);
        
        if (!file.good()) break;
        
        char vr[2];
        file.read(vr, 2);
        
        uint32_t length = 0;
        if (vr[0] == 'O' || vr[0] == 'S' || vr[0] == 'U') {
            file.seekg(2, std::ios::cur); // Skip reserved
            file.read(reinterpret_cast<char*>(&length), 4);
        } else {
            uint16_t len16;
            file.read(reinterpret_cast<char*>(&len16), 2);
            length = len16;
        }
        
        if (length == 0xFFFFFFFF || length > 10000000) {
            break; // Undefined length or too large
        }
        
        std::vector<char> data(length);
        file.read(data.data(), length);
        
        // Store string tags
        if (group != 0x7FE0) { // Skip pixel data
            std::string value(data.begin(), data.end());
            // Trim trailing nulls/spaces
            while (!value.empty() && (value.back() == '\0' || value.back() == ' ')) {
                value.pop_back();
            }
            setTag(group, element, value);
        }
    }
    
    MB_LOG_DEBUG("Loaded DICOM file: " + filepath);
    return true;
}

bool DicomDataset::saveToFile(const std::string& filepath) const {
    std::ofstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        MB_LOG_ERROR("Cannot create DICOM file: " + filepath);
        return false;
    }
    
    // Write 128-byte preamble
    std::vector<char> preamble(128, 0);
    file.write(preamble.data(), 128);
    
    // Write DICM magic
    file.write("DICM", 4);
    
    // Write tags in order
    for (const auto& [tag, value] : pImpl->tags) {
        file.write(reinterpret_cast<const char*>(&tag.group), 2);
        file.write(reinterpret_cast<const char*>(&tag.element), 2);
        
        // Simple: use LO VR for all
        file.write("LO", 2);
        
        uint16_t len = static_cast<uint16_t>(value.size());
        if (len % 2 != 0) len++; // Pad to even
        file.write(reinterpret_cast<const char*>(&len), 2);
        
        file.write(value.c_str(), value.size());
        if (value.size() % 2 != 0) {
            file.write(" ", 1); // Pad
        }
    }
    
    MB_LOG_DEBUG("Saved DICOM file: " + filepath);
    return true;
}

bool DicomDataset::hasPixelData() const {
    return !pImpl->pixel_data.empty();
}

std::vector<uint8_t> DicomDataset::getPixelData() const {
    return pImpl->pixel_data;
}

void DicomDataset::setPixelData(const std::vector<uint8_t>& data) {
    pImpl->pixel_data = data;
}

} // namespace medibridge
