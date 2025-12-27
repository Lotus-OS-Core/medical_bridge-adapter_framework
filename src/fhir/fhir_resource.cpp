#include "medibridge/fhir/fhir_resource.hpp"
#include "medibridge/core/logger.hpp"
#include <sstream>
#include <map>
#include <vector>
#include <stdexcept>

namespace medibridge {

// Simple JSON value representation
struct JsonValue {
    enum class Type { Null, Bool, Int, String, Array, Object };
    Type type = Type::Null;
    
    bool bool_val = false;
    int int_val = 0;
    std::string string_val;
    std::vector<JsonValue> array_val;
    std::map<std::string, JsonValue> object_val;
    
    JsonValue() = default;
    explicit JsonValue(bool b) : type(Type::Bool), bool_val(b) {}
    explicit JsonValue(int i) : type(Type::Int), int_val(i) {}
    explicit JsonValue(const std::string& s) : type(Type::String), string_val(s) {}
    
    std::string serialize(int indent = 0) const {
        std::string pad(indent * 2, ' ');
        std::ostringstream ss;
        
        switch (type) {
            case Type::Null:
                ss << "null";
                break;
            case Type::Bool:
                ss << (bool_val ? "true" : "false");
                break;
            case Type::Int:
                ss << int_val;
                break;
            case Type::String:
                ss << "\"" << string_val << "\"";
                break;
            case Type::Array:
                ss << "[\n";
                for (size_t i = 0; i < array_val.size(); ++i) {
                    ss << pad << "  " << array_val[i].serialize(indent + 1);
                    if (i < array_val.size() - 1) ss << ",";
                    ss << "\n";
                }
                ss << pad << "]";
                break;
            case Type::Object:
                ss << "{\n";
                size_t idx = 0;
                for (const auto& [k, v] : object_val) {
                    ss << pad << "  \"" << k << "\": " << v.serialize(indent + 1);
                    if (idx < object_val.size() - 1) ss << ",";
                    ss << "\n";
                    ++idx;
                }
                ss << pad << "}";
                break;
        }
        
        return ss.str();
    }
};

struct FHIRResource::Impl {
    JsonValue root;
    std::string validation_error;
    
    Impl() {
        root.type = JsonValue::Type::Object;
    }
    
    // Navigate to path and return pointer (creates if needed)
    JsonValue* navigateTo(const std::string& path, bool create = false) {
        if (path.empty()) return &root;
        
        JsonValue* current = &root;
        std::istringstream stream(path);
        std::string part;
        
        while (std::getline(stream, part, '/')) {
            if (part.empty()) continue;
            
            if (current->type != JsonValue::Type::Object) {
                if (!create) return nullptr;
                current->type = JsonValue::Type::Object;
            }
            
            auto it = current->object_val.find(part);
            if (it == current->object_val.end()) {
                if (!create) return nullptr;
                current->object_val[part] = JsonValue();
            }
            
            current = &current->object_val[part];
        }
        
        return current;
    }
};

FHIRResource::FHIRResource() : pImpl(std::make_unique<Impl>()) {}

FHIRResource::FHIRResource(const std::string& resource_type) : FHIRResource() {
    setResourceType(resource_type);
}

FHIRResource::FHIRResource(const std::string& json_string, bool parse) : FHIRResource() {
    if (parse) {
        parseJson(json_string);
    }
}

FHIRResource::~FHIRResource() = default;

std::string FHIRResource::getId() const {
    return getString("id").value_or("");
}

std::string FHIRResource::getPatientId() const {
    // Try different paths based on resource type
    auto ref = getString("subject/reference");
    if (ref) {
        // Extract ID from reference like "Patient/123"
        size_t pos = ref->find('/');
        if (pos != std::string::npos) {
            return ref->substr(pos + 1);
        }
        return *ref;
    }
    
    // For Patient resource
    return getString("id").value_or("");
}

std::optional<std::string> FHIRResource::getAccessionNumber() const {
    // Look in identifier array for accession number
    return getString("accessionNumber");
}

MetadataMap FHIRResource::getCommonMetadata() const {
    MetadataMap meta;
    meta["resource_type"] = getResourceType();
    meta["id"] = getId();
    meta["patient_id"] = getPatientId();
    if (auto acc = getAccessionNumber()) {
        meta["accession_number"] = *acc;
    }
    return meta;
}

std::string FHIRResource::toJson() const {
    return pImpl->root.serialize();
}

std::string FHIRResource::getResourceType() const {
    return getString("resourceType").value_or("");
}

void FHIRResource::setResourceType(const std::string& type) {
    setString("resourceType", type);
}

std::optional<std::string> FHIRResource::getString(const std::string& path) const {
    JsonValue* val = const_cast<Impl*>(pImpl.get())->navigateTo(path, false);
    if (val && val->type == JsonValue::Type::String) {
        return val->string_val;
    }
    return std::nullopt;
}

std::optional<int> FHIRResource::getInt(const std::string& path) const {
    JsonValue* val = const_cast<Impl*>(pImpl.get())->navigateTo(path, false);
    if (val && val->type == JsonValue::Type::Int) {
        return val->int_val;
    }
    return std::nullopt;
}

std::optional<bool> FHIRResource::getBool(const std::string& path) const {
    JsonValue* val = const_cast<Impl*>(pImpl.get())->navigateTo(path, false);
    if (val && val->type == JsonValue::Type::Bool) {
        return val->bool_val;
    }
    return std::nullopt;
}

void FHIRResource::setString(const std::string& path, const std::string& value) {
    JsonValue* val = pImpl->navigateTo(path, true);
    if (val) {
        val->type = JsonValue::Type::String;
        val->string_val = value;
    }
}

void FHIRResource::setInt(const std::string& path, int value) {
    JsonValue* val = pImpl->navigateTo(path, true);
    if (val) {
        val->type = JsonValue::Type::Int;
        val->int_val = value;
    }
}

void FHIRResource::setBool(const std::string& path, bool value) {
    JsonValue* val = pImpl->navigateTo(path, true);
    if (val) {
        val->type = JsonValue::Type::Bool;
        val->bool_val = value;
    }
}

void FHIRResource::setArray(const std::string& path, const std::vector<std::string>& values) {
    JsonValue* val = pImpl->navigateTo(path, true);
    if (val) {
        val->type = JsonValue::Type::Array;
        val->array_val.clear();
        for (const auto& v : values) {
            val->array_val.push_back(JsonValue(v));
        }
    }
}

FHIRResource FHIRResource::createPatient(const std::string& id, const std::string& name) {
    FHIRResource patient("Patient");
    patient.setString("id", id);
    patient.setString("name/0/family", name);
    patient.setBool("active", true);
    return patient;
}

FHIRResource FHIRResource::createImagingStudy(const std::string& patient_ref, const std::string& study_uid) {
    FHIRResource study("ImagingStudy");
    study.setString("subject/reference", patient_ref);
    study.setString("uid", study_uid);
    study.setString("status", "available");
    return study;
}

FHIRResource FHIRResource::createServiceRequest(const std::string& patient_ref, const std::string& code) {
    FHIRResource request("ServiceRequest");
    request.setString("subject/reference", patient_ref);
    request.setString("code/coding/0/code", code);
    request.setString("status", "active");
    request.setString("intent", "order");
    return request;
}

bool FHIRResource::parseJson(const std::string& json) {
    // Simplified JSON parser for basic cases
    // In production, use nlohmann/json or similar
    
    if (json.empty()) {
        pImpl->validation_error = "Empty JSON";
        return false;
    }
    
    // Very basic parsing - look for resourceType
    size_t pos = json.find("\"resourceType\"");
    if (pos != std::string::npos) {
        size_t colon = json.find(':', pos);
        size_t quote1 = json.find('"', colon);
        size_t quote2 = json.find('"', quote1 + 1);
        if (quote1 != std::string::npos && quote2 != std::string::npos) {
            setResourceType(json.substr(quote1 + 1, quote2 - quote1 - 1));
        }
    }
    
    // Look for id
    pos = json.find("\"id\"");
    if (pos != std::string::npos) {
        size_t colon = json.find(':', pos);
        size_t quote1 = json.find('"', colon);
        size_t quote2 = json.find('"', quote1 + 1);
        if (quote1 != std::string::npos && quote2 != std::string::npos) {
            setString("id", json.substr(quote1 + 1, quote2 - quote1 - 1));
        }
    }
    
    pImpl->validation_error.clear();
    return true;
}

bool FHIRResource::isValid() const {
    return pImpl->validation_error.empty() && !getResourceType().empty();
}

std::string FHIRResource::getValidationError() const {
    return pImpl->validation_error;
}

} // namespace medibridge
