#pragma once

/**
 * @file medibridge.hpp
 * @brief Main header for MediBridge++ library
 * 
 * MediBridge++ - Medical Interoperability Framework
 * A flexible C++ library for PACS integration supporting DICOM, HL7 v2, and FHIR
 * 
 * @version 1.0.0
 */

// Core
#include "medibridge/core/types.hpp"
#include "medibridge/core/logger.hpp"

// Interfaces
#include "medibridge/interfaces/medical_object.hpp"

// DICOM
#include "medibridge/dicom/dicom_dataset.hpp"
#include "medibridge/dicom/dicom_scu.hpp"
#include "medibridge/dicom/dicom_scp.hpp"

// HL7 v2
#include "medibridge/hl7/hl7_message.hpp"
#include "medibridge/hl7/mllp_handler.hpp"

// FHIR
#include "medibridge/fhir/fhir_resource.hpp"
#include "medibridge/fhir/fhir_client.hpp"

namespace medibridge {

/**
 * @brief Library version info
 */
struct Version {
    static constexpr int MAJOR = 1;
    static constexpr int MINOR = 0;
    static constexpr int PATCH = 0;
    
    static std::string toString() {
        return std::to_string(MAJOR) + "." + 
               std::to_string(MINOR) + "." + 
               std::to_string(PATCH);
    }
};

/**
 * @brief Initialize the library
 * Call once at application startup
 */
void initialize();

/**
 * @brief Shutdown the library
 * Call before application exit
 */
void shutdown();

} // namespace medibridge
