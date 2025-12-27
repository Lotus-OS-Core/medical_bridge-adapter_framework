/**
 * @file test_integration.cpp
 * @brief Integration tests for cross-protocol functionality
 */

#include "medibridge/medibridge.hpp"
#include "medibridge/protocol/unified_protocol.hpp"
#include <iostream>
#include <cassert>

using namespace medibridge;

void test_hl7_to_dicom_worklist() {
    std::cout << "Test: HL7 to DICOM Worklist Conversion... ";
    
    // Create HL7 ORM message
    std::string raw_orm = 
        "MSH|^~\\&|RIS|HOSP|PACS|HOSP|202312251200||ORM^O01|MSG001|P|2.5\r"
        "PID|1||PAT123|||PATIENT^TEST\r"
        "ORC|NW|ORD001||FILL001|SC\r"
        "OBR|1|ORD001|FILL001|CT^CT CHEST|||202312261000||||||||ACC999";
    
    HL7Message orm(raw_orm);
    
    // Convert to worklist
    auto mwl = UnifiedProtocol::instance().hl7ToWorklist(orm);
    
    assert(mwl != nullptr && "Worklist item should be created");
    assert(mwl->getPatientId() == "PAT123" && "Patient ID should match");
    assert(mwl->getAccessionNumber().value() == "ACC999" && "Accession should match");
    
    std::cout << "PASSED\n";
}

void test_dicom_to_fhir_study() {
    std::cout << "Test: DICOM to FHIR ImagingStudy Conversion... ";
    
    // Create DICOM dataset
    DicomDataset ds;
    ds.setPatientId("FHIRPAT001");
    ds.setStudyInstanceUID("1.2.3.4.5.FHIR");
    ds.setModality("MR");
    ds.setAccessionNumber("FHIRACC001");
    
    // Convert to FHIR
    auto study = UnifiedProtocol::instance().dicomToImagingStudy(ds);
    
    assert(study != nullptr && "FHIR resource should be created");
    assert(study->getResourceType() == "ImagingStudy" && "Should be ImagingStudy");
    assert(study->getString("uid").value() == "1.2.3.4.5.FHIR" && "UID should match");
    assert(study->getPatientId() == "FHIRPAT001" && "Patient ID should match");
    
    std::cout << "PASSED\n";
}

void test_unified_metadata() {
    std::cout << "Test: Unified Metadata Across Protocols... ";
    
    // Create objects from each protocol
    DicomDataset dicom;
    dicom.setPatientId("UNIFIED001");
    dicom.setAccessionNumber("ACC001");
    
    HL7Message hl7;
    hl7.addSegment("MSH");
    hl7.setField("MSH", 9, "ADT^A01");
    hl7.setField("MSH", 10, "CTRL001");
    hl7.addSegment("PID");
    hl7.setField("PID", 3, "UNIFIED001");
    
    FHIRResource fhir("Patient");
    fhir.setString("id", "UNIFIED001");
    
    // Test that all implement IMedicalObject correctly
    auto dicom_meta = dicom.getCommonMetadata();
    auto hl7_meta = hl7.getCommonMetadata();
    auto fhir_meta = fhir.getCommonMetadata();
    
    assert(dicom_meta["patient_id"] == "UNIFIED001" && "DICOM patient ID");
    assert(hl7_meta["patient_id"] == "UNIFIED001" && "HL7 patient ID");
    assert(fhir_meta["id"] == "UNIFIED001" && "FHIR ID");
    
    assert(dicom.getStandardType() == "DICOM" && "DICOM type");
    assert(hl7.getStandardType() == "HL7v2" && "HL7 type");
    assert(fhir.getStandardType() == "FHIR" && "FHIR type");
    
    std::cout << "PASSED\n";
}

void test_standard_config() {
    std::cout << "Test: Standard Configuration... ";
    
    StandardConfig config;
    config.dicom_ae_title = "TEST_AE";
    config.dicom_port = 11113;
    config.hl7_port = 2576;
    config.fhir_base_url = "http://localhost:8080/fhir";
    config.enable_worklist = true;
    config.enable_storage = true;
    
    // Save to file
    std::string config_path = "/tmp/medibridge_test.conf";
    config.saveToFile(config_path);
    
    // Load from file
    StandardConfig loaded = StandardConfig::fromFile(config_path);
    
    assert(loaded.dicom_ae_title == "TEST_AE" && "AE title should match");
    assert(loaded.dicom_port == 11113 && "DICOM port should match");
    assert(loaded.hl7_port == 2576 && "HL7 port should match");
    
    std::cout << "PASSED\n";
}

void test_protocol_routing() {
    std::cout << "Test: Protocol Routing Setup... ";
    
    StandardConfig config;
    config.dicom_ae_title = "ROUTER";
    config.dicom_port = 11114;
    
    // Add routing rules
    config.pacs_destinations["CT"] = {"PACS_CT", "192.168.1.100", 104, {}};
    config.pacs_destinations["MR"] = {"PACS_MR", "192.168.1.101", 104, {}};
    config.pacs_destinations["DEFAULT"] = {"PACS_MAIN", "192.168.1.50", 104, {}};
    
    // Create solution (don't start - just test configuration)
    StandardPACSSolution solution(config);
    
    // Add another route
    solution.addRoute("US", {"PACS_US", "192.168.1.102", 104, {}});
    
    // Check stats are initialized
    auto stats = solution.getStats();
    assert(stats.images_received == 0 && "Initial stats should be zero");
    assert(stats.images_forwarded == 0 && "Initial stats should be zero");
    
    std::cout << "PASSED\n";
}

void test_json_conversion_roundtrip() {
    std::cout << "Test: JSON Conversion Roundtrip... ";
    
    // DICOM to JSON
    DicomDataset dicom;
    dicom.setPatientId("ROUND001");
    dicom.setPatientName("ROUNDTRIP^TEST");
    dicom.setModality("XA");
    
    std::string dicom_json = dicom.toJson();
    assert(dicom_json.find("ROUND001") != std::string::npos);
    
    // HL7 to JSON
    HL7Message hl7;
    hl7.addSegment("MSH");
    hl7.setField("MSH", 9, "ADT^A01");
    hl7.setField("MSH", 10, "ROUNDMSG");
    hl7.addSegment("PID");
    hl7.setField("PID", 3, "ROUND001");
    
    std::string hl7_json = hl7.toJson();
    assert(hl7_json.find("ADT^A01") != std::string::npos);
    
    // FHIR to JSON
    FHIRResource fhir("Patient");
    fhir.setString("id", "ROUND001");
    
    std::string fhir_json = fhir.toJson();
    assert(fhir_json.find("Patient") != std::string::npos);
    
    std::cout << "PASSED\n";
}

void test_error_handling() {
    std::cout << "Test: Error Handling... ";
    
    // Invalid HL7 message
    HL7Message invalid_hl7("NOT_AN_HL7_MESSAGE");
    assert(!invalid_hl7.isValid() && "Invalid HL7 should fail validation");
    assert(!invalid_hl7.getValidationError().empty() && "Should have error message");
    
    // Missing DICOM tags
    DicomDataset empty_dicom;
    auto missing = empty_dicom.getTag(0x9999, 0x9999);
    assert(!missing.has_value() && "Missing tag should return nullopt");
    
    // Empty FHIR resource
    FHIRResource empty_fhir;
    assert(!empty_fhir.isValid() && "Empty FHIR should not be valid");
    
    std::cout << "PASSED\n";
}

int main() {
    std::cout << "\n===== Integration Tests =====\n\n";
    
    try {
        test_hl7_to_dicom_worklist();
        test_dicom_to_fhir_study();
        test_unified_metadata();
        test_standard_config();
        test_protocol_routing();
        test_json_conversion_roundtrip();
        test_error_handling();
        
        std::cout << "\n===== All Integration Tests PASSED =====\n\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "\nTest FAILED with exception: " << e.what() << "\n";
        return 1;
    }
}
