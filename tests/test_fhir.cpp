/**
 * @file test_fhir.cpp
 * @brief Unit tests for FHIR module
 */

#include "medibridge/fhir/fhir_resource.hpp"
#include <iostream>
#include <cassert>

using namespace medibridge;

void test_fhir_resource_creation() {
    std::cout << "Test: FHIR Resource Creation... ";
    
    FHIRResource patient("Patient");
    
    assert(patient.getResourceType() == "Patient" && "Resource type should be Patient");
    assert(patient.isValid() && "Resource should be valid");
    
    patient.setString("id", "patient-123");
    patient.setString("name/0/family", "Smith");
    patient.setString("name/0/given/0", "John");
    patient.setBool("active", true);
    
    assert(patient.getId() == "patient-123" && "ID should match");
    assert(patient.getString("name/0/family").value() == "Smith" && "Family name should match");
    assert(patient.getBool("active").value() == true && "Active should be true");
    
    std::cout << "PASSED\n";
}

void test_fhir_medical_object() {
    std::cout << "Test: FHIR IMedicalObject Interface... ";
    
    FHIRResource resource("ImagingStudy");
    resource.setString("id", "study-456");
    resource.setString("subject/reference", "Patient/patient-123");
    
    assert(resource.getId() == "study-456" && "getId should return id");
    assert(resource.getPatientId() == "patient-123" && "getPatientId should extract from reference");
    assert(resource.getStandardType() == "FHIR" && "Standard type should be FHIR");
    
    auto meta = resource.getCommonMetadata();
    assert(meta["resource_type"] == "ImagingStudy" && "Metadata resource_type mismatch");
    assert(meta["id"] == "study-456" && "Metadata id mismatch");
    
    std::cout << "PASSED\n";
}

void test_fhir_patient_factory() {
    std::cout << "Test: FHIR Patient Factory... ";
    
    auto patient = FHIRResource::createPatient("pat-999", "Johnson");
    
    assert(patient.getResourceType() == "Patient" && "Should be Patient resource");
    assert(patient.getId() == "pat-999" && "ID should match");
    assert(patient.getBool("active").value() == true && "Should be active");
    
    std::cout << "PASSED\n";
}

void test_fhir_imaging_study_factory() {
    std::cout << "Test: FHIR ImagingStudy Factory... ";
    
    auto study = FHIRResource::createImagingStudy("Patient/pat-123", "1.2.3.4.5.6.7.8");
    
    assert(study.getResourceType() == "ImagingStudy" && "Should be ImagingStudy");
    assert(study.getString("uid").value() == "1.2.3.4.5.6.7.8" && "UID should match");
    assert(study.getString("status").value() == "available" && "Status should be available");
    assert(study.getPatientId() == "pat-123" && "Patient ID should be extracted");
    
    std::cout << "PASSED\n";
}

void test_fhir_service_request_factory() {
    std::cout << "Test: FHIR ServiceRequest Factory... ";
    
    auto request = FHIRResource::createServiceRequest("Patient/pat-456", "CT-CHEST");
    
    assert(request.getResourceType() == "ServiceRequest" && "Should be ServiceRequest");
    assert(request.getString("status").value() == "active" && "Status should be active");
    assert(request.getString("intent").value() == "order" && "Intent should be order");
    
    std::cout << "PASSED\n";
}

void test_fhir_json_serialization() {
    std::cout << "Test: FHIR JSON Serialization... ";
    
    FHIRResource resource("Observation");
    resource.setString("id", "obs-001");
    resource.setString("status", "final");
    resource.setString("code/coding/0/code", "12345");
    resource.setInt("valueInteger", 42);
    
    std::string json = resource.toJson();
    
    assert(json.find("\"resourceType\"") != std::string::npos && "Should have resourceType");
    assert(json.find("Observation") != std::string::npos && "Should contain Observation");
    assert(json.find("\"id\"") != std::string::npos && "Should have id");
    assert(json.find("obs-001") != std::string::npos && "Should contain id value");
    
    std::cout << "PASSED\n";
}

void test_fhir_json_parsing() {
    std::cout << "Test: FHIR JSON Parsing... ";
    
    std::string json = R"({
        "resourceType": "Patient",
        "id": "parsed-patient",
        "active": true
    })";
    
    FHIRResource resource(json, true);
    
    assert(resource.isValid() && "Parsed resource should be valid");
    assert(resource.getResourceType() == "Patient" && "Resource type should be Patient");
    assert(resource.getId() == "parsed-patient" && "ID should match");
    
    std::cout << "PASSED\n";
}

void test_fhir_nested_paths() {
    std::cout << "Test: FHIR Nested Paths... ";
    
    FHIRResource resource("DiagnosticReport");
    
    resource.setString("id", "report-001");
    resource.setString("code/coding/0/system", "http://loinc.org");
    resource.setString("code/coding/0/code", "29463-7");
    resource.setString("code/coding/0/display", "Body Weight");
    
    auto system = resource.getString("code/coding/0/system");
    auto code = resource.getString("code/coding/0/code");
    
    assert(system.has_value() && "System should exist");
    assert(code.has_value() && code.value() == "29463-7" && "Code should match");
    
    std::cout << "PASSED\n";
}

void test_fhir_data_types() {
    std::cout << "Test: FHIR Data Types... ";
    
    FHIRResource resource("Observation");
    
    resource.setString("id", "obs-types");
    resource.setInt("valueInteger", 100);
    resource.setBool("hasMembers", false);
    
    auto str_val = resource.getString("id");
    auto int_val = resource.getInt("valueInteger");
    auto bool_val = resource.getBool("hasMembers");
    auto missing = resource.getString("nonexistent");
    
    assert(str_val.has_value() && str_val.value() == "obs-types");
    assert(int_val.has_value() && int_val.value() == 100);
    assert(bool_val.has_value() && bool_val.value() == false);
    assert(!missing.has_value() && "Missing path should return nullopt");
    
    std::cout << "PASSED\n";
}

int main() {
    std::cout << "\n===== FHIR Module Tests =====\n\n";
    
    try {
        test_fhir_resource_creation();
        test_fhir_medical_object();
        test_fhir_patient_factory();
        test_fhir_imaging_study_factory();
        test_fhir_service_request_factory();
        test_fhir_json_serialization();
        test_fhir_json_parsing();
        test_fhir_nested_paths();
        test_fhir_data_types();
        
        std::cout << "\n===== All FHIR Tests PASSED =====\n\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "\nTest FAILED with exception: " << e.what() << "\n";
        return 1;
    }
}
