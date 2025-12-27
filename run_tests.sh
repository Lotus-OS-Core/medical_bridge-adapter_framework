#!/bin/bash
# MediBridge++ Test Runner
# Builds and runs all tests

set -e

echo "========================================="
echo "  MediBridge++  Test  Suite"
echo "  BLUE LOTUS HEALTH SOLUTION"
echo "========================================="
echo

# Check for build directory
if [ ! -d "build" ]; then
    echo "Creating build directory..."
    mkdir build
fi

cd build

# Configure
echo "Configuring with CMake..."
cmake .. -DMEDIBRIDGE_BUILD_TESTS=ON -DMEDIBRIDGE_BUILD_EXAMPLES=ON

# Build
echo
echo "Building..."
make -j$(nproc)

echo
echo "========================================="
echo "  Running Tests"
echo "========================================="
echo

# Run tests
FAILED=0

echo "--- HL7 Module Tests ---"
if ./test_hl7; then
    echo "HL7 Tests: PASSED"
else
    echo "HL7 Tests: FAILED"
    FAILED=1
fi

echo
echo "--- DICOM Module Tests ---"
if ./test_dicom; then
    echo "DICOM Tests: PASSED"
else
    echo "DICOM Tests: FAILED"
    FAILED=1
fi

echo
echo "--- FHIR Module Tests ---"
if ./test_fhir; then
    echo "FHIR Tests: PASSED"
else
    echo "FHIR Tests: FAILED"
    FAILED=1
fi

echo
echo "--- Integration Tests ---"
if ./test_integration; then
    echo "Integration Tests: PASSED"
else
    echo "Integration Tests: FAILED"
    FAILED=1
fi

echo
echo "========================================="
if [ $FAILED -eq 0 ]; then
    echo "  All Tests PASSED!"
else
    echo "  Some Tests FAILED!"
fi
echo "========================================="

exit $FAILED
