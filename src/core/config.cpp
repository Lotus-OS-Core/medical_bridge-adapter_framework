#include "medibridge/core/types.hpp"
#include <fstream>
#include <sstream>
#include <map>
#include <stdexcept>

namespace medibridge {

class ConfigManager {
public:
    static ConfigManager& instance() {
        static ConfigManager inst;
        return inst;
    }
    
    void loadFromFile(const std::string& filepath) {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open config file: " + filepath);
        }
        
        std::string line;
        std::string current_section;
        
        while (std::getline(file, line)) {
            // Skip comments and empty lines
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            
            // Section header
            if (line[0] == '[') {
                size_t end = line.find(']');
                if (end != std::string::npos) {
                    current_section = line.substr(1, end - 1);
                }
                continue;
            }
            
            // Key=Value
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                std::string key = line.substr(0, eq);
                std::string value = line.substr(eq + 1);
                // Trim whitespace
                while (!key.empty() && isspace(key.back())) key.pop_back();
                while (!value.empty() && isspace(value.front())) value.erase(0, 1);
                
                std::string full_key = current_section.empty() ? key : current_section + "." + key;
                values_[full_key] = value;
            }
        }
    }
    
    std::string getString(const std::string& key, const std::string& default_val = "") const {
        auto it = values_.find(key);
        return it != values_.end() ? it->second : default_val;
    }
    
    int getInt(const std::string& key, int default_val = 0) const {
        auto it = values_.find(key);
        if (it != values_.end()) {
            try { return std::stoi(it->second); }
            catch (...) { return default_val; }
        }
        return default_val;
    }
    
    bool getBool(const std::string& key, bool default_val = false) const {
        auto it = values_.find(key);
        if (it != values_.end()) {
            return it->second == "true" || it->second == "1" || it->second == "yes";
        }
        return default_val;
    }
    
    void set(const std::string& key, const std::string& value) {
        values_[key] = value;
    }
    
    AEConfig getDicomConfig(const std::string& prefix = "dicom") const {
        AEConfig cfg;
        cfg.ae_title = getString(prefix + ".ae_title", "MEDIBRIDGE");
        cfg.host = getString(prefix + ".host", "0.0.0.0");
        cfg.port = static_cast<uint16_t>(getInt(prefix + ".port", 11112));
        return cfg;
    }
    
    HL7Config getHL7Config(const std::string& prefix = "hl7") const {
        HL7Config cfg;
        cfg.sending_app = getString(prefix + ".sending_app", "MEDIBRIDGE");
        cfg.sending_facility = getString(prefix + ".sending_facility", "FACILITY");
        cfg.receiving_app = getString(prefix + ".receiving_app", "");
        cfg.receiving_facility = getString(prefix + ".receiving_facility", "");
        cfg.listen_port = static_cast<uint16_t>(getInt(prefix + ".port", 2575));
        return cfg;
    }
    
    FHIRConfig getFHIRConfig(const std::string& prefix = "fhir") const {
        FHIRConfig cfg;
        cfg.base_url = getString(prefix + ".base_url", "http://localhost:8080/fhir");
        cfg.auth_token = getString(prefix + ".auth_token", "");
        cfg.use_oauth2 = getBool(prefix + ".use_oauth2", false);
        cfg.client_id = getString(prefix + ".client_id", "");
        cfg.client_secret = getString(prefix + ".client_secret", "");
        return cfg;
    }

private:
    ConfigManager() = default;
    std::map<std::string, std::string> values_;
};

} // namespace medibridge
