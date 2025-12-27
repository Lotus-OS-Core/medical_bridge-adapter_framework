#include "medibridge/interfaces/medical_object.hpp"
#include <vector>
#include <algorithm>

namespace medibridge {

/**
 * @brief Registry for message handlers
 */
class HandlerRegistry {
public:
    static HandlerRegistry& instance() {
        static HandlerRegistry inst;
        return inst;
    }
    
    void registerHandler(std::shared_ptr<IMessageHandler> handler) {
        handlers_.push_back(handler);
    }
    
    void unregisterHandler(std::shared_ptr<IMessageHandler> handler) {
        handlers_.erase(
            std::remove(handlers_.begin(), handlers_.end(), handler),
            handlers_.end()
        );
    }
    
    Result<bool> dispatch(std::shared_ptr<IMedicalObject> obj) {
        for (auto& handler : handlers_) {
            if (handler->canHandle(*obj)) {
                auto result = handler->handle(obj);
                if (!result.success) {
                    return result;
                }
            }
        }
        return Result<bool>::Ok(true);
    }
    
    std::vector<std::shared_ptr<IMessageHandler>>& handlers() {
        return handlers_;
    }

private:
    std::vector<std::shared_ptr<IMessageHandler>> handlers_;
};

/**
 * @brief Registry for protocol mappers
 */
class MapperRegistry {
public:
    static MapperRegistry& instance() {
        static MapperRegistry inst;
        return inst;
    }
    
    void registerMapper(std::shared_ptr<IMapper> mapper) {
        std::string key = mapper->sourceType() + "->" + mapper->targetType();
        mappers_[key] = mapper;
    }
    
    std::shared_ptr<IMedicalObject> map(const IMedicalObject& source, 
                                         const std::string& target_type) {
        std::string key = source.getStandardType() + "->" + target_type;
        auto it = mappers_.find(key);
        if (it != mappers_.end()) {
            return it->second->map(source);
        }
        return nullptr;
    }
    
    bool canMap(const std::string& source_type, const std::string& target_type) const {
        std::string key = source_type + "->" + target_type;
        return mappers_.find(key) != mappers_.end();
    }

private:
    std::map<std::string, std::shared_ptr<IMapper>> mappers_;
};

/**
 * @brief Event dispatcher
 */
class EventDispatcher {
public:
    static EventDispatcher& instance() {
        static EventDispatcher inst;
        return inst;
    }
    
    void addHandler(std::shared_ptr<IEventHandler> handler) {
        handlers_.push_back(handler);
    }
    
    void removeHandler(std::shared_ptr<IEventHandler> handler) {
        handlers_.erase(
            std::remove(handlers_.begin(), handlers_.end(), handler),
            handlers_.end()
        );
    }
    
    void fireAssociationReceived(const std::string& ae) {
        for (auto& h : handlers_) h->onAssociationReceived(ae);
    }
    
    void fireImageReceived(const std::string& uid) {
        for (auto& h : handlers_) h->onImageReceived(uid);
    }
    
    void fireHL7MessageReceived(const std::string& type) {
        for (auto& h : handlers_) h->onHL7MessageReceived(type);
    }
    
    void fireError(const std::string& error) {
        for (auto& h : handlers_) h->onError(error);
    }

private:
    std::vector<std::shared_ptr<IEventHandler>> handlers_;
};

} // namespace medibridge
