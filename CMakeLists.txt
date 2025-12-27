cmake_minimum_required(VERSION 3.16)
project(MediBridge VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(MEDIBRIDGE_BUILD_EXAMPLES "Build example applications" ON)
option(MEDIBRIDGE_BUILD_TESTS "Build unit tests" ON)

# Find dependencies
find_package(Boost REQUIRED COMPONENTS system)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Core library
add_library(medibridge
    # Core
    src/core/logger.cpp
    src/core/config.cpp
    src/core/thread_pool.cpp
    
    # Interfaces
    src/interfaces/medical_object.cpp
    
    # DICOM
    src/dicom/dicom_dataset.cpp
    src/dicom/dicom_scu.cpp
    src/dicom/dicom_scp.cpp
    
    # HL7
    src/hl7/hl7_message.cpp
    src/hl7/mllp_handler.cpp
    
    # FHIR
    src/fhir/fhir_resource.cpp
    src/fhir/fhir_client.cpp
    
    # Protocol
    src/protocol/unified_protocol.cpp
)

target_include_directories(medibridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(medibridge PUBLIC
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)

# Examples
if(MEDIBRIDGE_BUILD_EXAMPLES)
    add_executable(pacs_router examples/pacs_router.cpp)
    target_link_libraries(pacs_router medibridge)
    
    add_executable(mwl_server examples/mwl_server.cpp)
    target_link_libraries(mwl_server medibridge)
    
    add_executable(standard_solution examples/standard_solution.cpp)
    target_link_libraries(standard_solution medibridge)
endif()

# Tests
if(MEDIBRIDGE_BUILD_TESTS)
    enable_testing()
    
    add_executable(test_hl7 tests/test_hl7.cpp)
    target_link_libraries(test_hl7 medibridge)
    add_test(NAME HL7Tests COMMAND test_hl7)
    
    add_executable(test_dicom tests/test_dicom.cpp)
    target_link_libraries(test_dicom medibridge)
    add_test(NAME DICOMTests COMMAND test_dicom)
    
    add_executable(test_fhir tests/test_fhir.cpp)
    target_link_libraries(test_fhir medibridge)
    add_test(NAME FHIRTests COMMAND test_fhir)
    
    add_executable(test_integration tests/test_integration.cpp)
    target_link_libraries(test_integration medibridge)
    add_test(NAME IntegrationTests COMMAND test_integration)
endif()

# Install
install(TARGETS medibridge DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
