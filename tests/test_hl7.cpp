/**
 * @file test_hl7.cpp
 * @brief Unit tests for HL7 module
 */

#include "medibridge/hl7/hl7_message.hpp"
#include <iostream>
#include <cassert>

using namespace medibridge;

void test_hl7_parsing() {
    std::cout << "Test: HL7 Parsing... ";
    
    // Sample ADT^A01 message
    std::string raw_msg = 
        "MSH|^~\\&|SENDING_APP|SENDING_FAC|RECEIVING_APP|RECEIVING_FAC|202312251200||ADT^A01|123456|P|2.5\r"
        "PID|1||PAT001^^^HOSPITAL^MR||DOE^JOHN^A||19800101|M|||123 MAIN ST^^CITY^ST^12345\r"
        "PV1|1|I|ICU^101^A|E||67890^SMITH^JANE|||SUR||||ADM|A0|";
    
    HL7Message msg(raw_msg);
    
    assert(msg.isValid() && "Message should be valid");
    assert(msg.getMessageType() == "ADT^A01" && "Message type should be ADT^A01");
    assert(msg.getMessageControlId() == "123456" && "Control ID should be 123456");
    assert(msg.getSendingApplication() == "SENDING_APP" && "Sending app mismatch");
    assert(msg.getPatientId() == "PAT001" && "Patient ID should be PAT001");
    
    std::cout << "PASSED\n";
}

void test_hl7_pid_segment() {
    std::cout << "Test: HL7 PID Segment... ";
    
    std::string raw_msg = 
        "MSH|^~\\&|APP|FAC|APP|FAC|202312251200||ADT^A01|1|P|2.5\r"
        "PID|1||12345^^^HOSP^MR||SMITH^JANE^M||19901215|F|||456 OAK AVE^^TOWN^CA^90210";
    
    HL7Message msg(raw_msg);
    auto pid = msg.getPID();
    
    assert(pid["patient_id"] == "12345" && "Patient ID mismatch");
    assert(pid["patient_name"] == "SMITH^JANE^M" && "Patient name mismatch");
    assert(pid["dob"] == "19901215" && "DOB mismatch");
    assert(pid["sex"] == "F" && "Sex mismatch");
    
    std::cout << "PASSED\n";
}

void test_hl7_orm_message() {
    std::cout << "Test: HL7 ORM Message... ";
    
    std::string raw_msg = 
        "MSH|^~\\&|RIS|HOSP|PACS|HOSP|202312251200||ORM^O01|MSG001|P|2.5\r"
        "PID|1||PAT999|||JONES^MARY\r"
        "ORC|NW|ORD123||FILL456|SC\r"
        "OBR|1|ORD123|FILL456|CT^CT CHEST|||202312251400||||||||ACC789";
    
    HL7Message msg(raw_msg);
    
    assert(msg.isValid() && "ORM message should be valid");
    assert(msg.getMessageType() == "ORM^O01" && "Should be ORM^O01");
    
    auto obr = msg.getOBR();
    assert(obr["placer_order"] == "ORD123" && "Placer order mismatch");
    assert(obr["filler_order"] == "FILL456" && "Filler order mismatch");
    assert(obr["accession_number"] == "ACC789" && "Accession number mismatch");
    
    auto orc = msg.getORC();
    assert(orc["order_control"] == "NW" && "Order control should be NW");
    
    std::cout << "PASSED\n";
}

void test_hl7_ack_generation() {
    std::cout << "Test: HL7 ACK Generation... ";
    
    std::string raw_msg = 
        "MSH|^~\\&|SENDER|FAC1|RECEIVER|FAC2|202312251200||ADT^A01|CTRL123|P|2.5\r"
        "PID|1||12345";
    
    HL7Message msg(raw_msg);
    
    // Generate positive ACK
    HL7Message ack = msg.createACK(true);
    
    assert(ack.isValid() && "ACK should be valid");
    assert(ack.getField("MSA", 1) == "AA" && "ACK code should be AA");
    assert(ack.getField("MSA", 2) == "CTRL123" && "ACK should reference original control ID");
    
    // Generate negative ACK
    HL7Message nack = msg.createACK(false, "Error occurred");
    assert(nack.getField("MSA", 1) == "AE" && "NACK code should be AE");
    
    std::cout << "PASSED\n";
}

void test_hl7_build() {
    std::cout << "Test: HL7 Message Building... ";
    
    HL7Message msg;
    
    msg.addSegment("MSH");
    msg.setField("MSH", 1, "|");
    msg.setField("MSH", 2, "^~\\&");
    msg.setField("MSH", 3, "TEST_APP");
    msg.setField("MSH", 9, "ADT^A08");
    msg.setField("MSH", 10, "NEWMSG001");
    
    msg.addSegment("PID");
    msg.setField("PID", 3, "NEWPAT001");
    msg.setField("PID", 5, "NEWPATIENT^FIRST");
    
    std::string built = msg.build();
    
    assert(built.find("MSH|") != std::string::npos && "Should contain MSH segment");
    assert(built.find("PID|") != std::string::npos && "Should contain PID segment");
    assert(built.find("TEST_APP") != std::string::npos && "Should contain app name");
    
    // Parse it back
    HL7Message parsed(built);
    assert(parsed.getPatientId() == "NEWPAT001" && "Parsed patient ID should match");
    
    std::cout << "PASSED\n";
}

void test_hl7_json() {
    std::cout << "Test: HL7 to JSON... ";
    
    std::string raw_msg = 
        "MSH|^~\\&|APP|FAC|APP|FAC|202312251200||ADT^A01|CTRL999|P|2.5\r"
        "PID|1||PAT123";
    
    HL7Message msg(raw_msg);
    std::string json = msg.toJson();
    
    assert(json.find("\"messageType\"") != std::string::npos && "JSON should have messageType");
    assert(json.find("\"patientId\"") != std::string::npos && "JSON should have patientId");
    assert(json.find("ADT^A01") != std::string::npos && "JSON should contain message type value");
    
    std::cout << "PASSED\n";
}

int main() {
    std::cout << "\n===== HL7 Module Tests =====\n\n";
    
    try {
        test_hl7_parsing();
        test_hl7_pid_segment();
        test_hl7_orm_message();
        test_hl7_ack_generation();
        test_hl7_build();
        test_hl7_json();
        
        std::cout << "\n===== All HL7 Tests PASSED =====\n\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "\nTest FAILED with exception: " << e.what() << "\n";
        return 1;
    }
}
