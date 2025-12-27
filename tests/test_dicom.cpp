/**
 * @file test_dicom.cpp
 * @brief Unit tests for DICOM module
 */

#include "medibridge/dicom/dicom_dataset.hpp"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace medibridge;

void test_dicom_dataset_creation() {
    std::cout << "Test: DICOM Dataset Creation... ";
    
    DicomDataset ds;
    
    ds.setPatientId("PAT001");
    ds.setPatientName("DOE^JOHN");
    ds.setStudyInstanceUID("1.2.3.4.5.6.7.8.9");
    ds.setSeriesInstanceUID("1.2.3.4.5.6.7.8.9.1");
    ds.setSOPInstanceUID("1.2.3.4.5.6.7.8.9.1.1");
    ds.setSOPClassUID("1.2.840.10008.5.1.4.1.1.2"); // CT Image Storage
    ds.setModality("CT");
    ds.setAccessionNumber("ACC123");
    
    assert(ds.getPatientId() == "PAT001" && "Patient ID mismatch");
    assert(ds.getPatientName() == "DOE^JOHN" && "Patient name mismatch");
    assert(ds.getStudyInstanceUID() == "1.2.3.4.5.6.7.8.9" && "Study UID mismatch");
    assert(ds.getModality() == "CT" && "Modality mismatch");
    assert(ds.getAccessionNumber().value() == "ACC123" && "Accession mismatch");
    
    std::cout << "PASSED\n";
}

void test_dicom_tag_access() {
    std::cout << "Test: DICOM Tag Access... ";
    
    DicomDataset ds;
    
    // Set using raw tags
    ds.setTag(0x0010, 0x0020, "RAWPAT001"); // Patient ID
    ds.setTag(0x0008, 0x0060, "MR");        // Modality
    ds.setTag(0x0020, 0x0010, "STUDY001"); // Study ID
    
    // Read back
    auto patient_id = ds.getTag(0x0010, 0x0020);
    auto modality = ds.getTag(0x0008, 0x0060);
    auto study_id = ds.getTag(0x0020, 0x0010);
    auto missing = ds.getTag(0x9999, 0x9999);
    
    assert(patient_id.has_value() && patient_id.value() == "RAWPAT001");
    assert(modality.has_value() && modality.value() == "MR");
    assert(study_id.has_value() && study_id.value() == "STUDY001");
    assert(!missing.has_value() && "Missing tag should return nullopt");
    
    std::cout << "PASSED\n";
}

void test_dicom_medical_object() {
    std::cout << "Test: DICOM IMedicalObject Interface... ";
    
    DicomDataset ds;
    ds.setPatientId("INTF001");
    ds.setPatientName("INTERFACE^TEST");
    ds.setSOPInstanceUID("1.2.3.4.5.999");
    ds.setAccessionNumber("INTACC001");
    
    // Test IMedicalObject interface
    assert(ds.getId() == "1.2.3.4.5.999" && "getId should return SOP Instance UID");
    assert(ds.getPatientId() == "INTF001" && "getPatientId mismatch");
    assert(ds.getAccessionNumber().value() == "INTACC001" && "getAccessionNumber mismatch");
    assert(ds.getStandardType() == "DICOM" && "Standard type should be DICOM");
    
    // Test metadata map
    auto meta = ds.getCommonMetadata();
    assert(meta["patient_id"] == "INTF001" && "Metadata patient_id mismatch");
    assert(meta["sop_instance_uid"] == "1.2.3.4.5.999" && "Metadata SOP UID mismatch");
    
    std::cout << "PASSED\n";
}

void test_dicom_json() {
    std::cout << "Test: DICOM to JSON... ";
    
    DicomDataset ds;
    ds.setPatientId("JSONPAT");
    ds.setPatientName("JSON^TEST");
    ds.setStudyInstanceUID("1.2.3.JSON");
    ds.setModality("US");
    
    std::string json = ds.toJson();
    
    assert(json.find("\"patientId\"") != std::string::npos && "JSON should have patientId");
    assert(json.find("JSONPAT") != std::string::npos && "JSON should contain patient ID value");
    assert(json.find("\"modality\"") != std::string::npos && "JSON should have modality");
    assert(json.find("US") != std::string::npos && "JSON should contain modality value");
    
    std::cout << "PASSED\n";
}

void test_dicom_file_io() {
    std::cout << "Test: DICOM File I/O... ";
    
    // Create a dataset
    DicomDataset ds;
    ds.setPatientId("FILEPAT");
    ds.setPatientName("FILE^TEST");
    ds.setStudyInstanceUID("1.2.3.FILE");
    ds.setSOPInstanceUID("1.2.3.FILE.1");
    ds.setSOPClassUID("1.2.840.10008.5.1.4.1.1.2");
    ds.setModality("CT");
    
    // Save to file
    std::string filepath = "/tmp/test_dicom.dcm";
    bool saved = ds.saveToFile(filepath);
    assert(saved && "Should save file successfully");
    assert(std::filesystem::exists(filepath) && "File should exist");
    
    // Load from file
    DicomDataset loaded;
    bool loaded_ok = loaded.loadFromFile(filepath);
    assert(loaded_ok && "Should load file successfully");
    assert(loaded.getPatientId() == "FILEPAT" && "Loaded patient ID should match");
    assert(loaded.getModality() == "CT" && "Loaded modality should match");
    
    // Cleanup
    std::filesystem::remove(filepath);
    
    std::cout << "PASSED\n";
}

void test_dicom_pixel_data() {
    std::cout << "Test: DICOM Pixel Data... ";
    
    DicomDataset ds;
    
    // Initially no pixel data
    assert(!ds.hasPixelData() && "Should have no pixel data initially");
    
    // Add pixel data
    std::vector<uint8_t> pixels = {0, 128, 255, 64, 192, 32};
    ds.setPixelData(pixels);
    
    assert(ds.hasPixelData() && "Should have pixel data after setting");
    
    auto retrieved = ds.getPixelData();
    assert(retrieved.size() == pixels.size() && "Pixel data size should match");
    assert(retrieved[0] == 0 && retrieved[1] == 128 && "Pixel values should match");
    
    std::cout << "PASSED\n";
}

int main() {
    std::cout << "\n===== DICOM Module Tests =====\n\n";
    
    try {
        test_dicom_dataset_creation();
        test_dicom_tag_access();
        test_dicom_medical_object();
        test_dicom_json();
        test_dicom_file_io();
        test_dicom_pixel_data();
        
        std::cout << "\n===== All DICOM Tests PASSED =====\n\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "\nTest FAILED with exception: " << e.what() << "\n";
        return 1;
    }
}
