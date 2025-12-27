#pragma once

#include "medibridge/core/types.hpp"
#include "hl7_message.hpp"
#include <functional>

namespace medibridge {

/**
 * @brief MLLP (Minimal Lower Layer Protocol) Handler
 * Handles HL7 message framing over TCP
 */
class MLLPHandler {
public:
    explicit MLLPHandler(const HL7Config& config);
    ~MLLPHandler();
    
    // Message callback - return ACK message
    using MessageCallback = std::function<HL7Message(const HL7Message&)>;
    void setMessageCallback(MessageCallback cb);
    
    // Server mode - listen for incoming messages
    Result<bool> startServer();
    void stopServer();
    bool isServerRunning() const;
    
    // Client mode - send message and receive ACK
    Result<HL7Message> sendMessage(const ConnectionInfo& target, const HL7Message& message);
    
    // Async send
    using SendCallback = std::function<void(Result<HL7Message>)>;
    void sendMessageAsync(const ConnectionInfo& target, const HL7Message& message, SendCallback cb);
    
    // Configuration
    void setTimeout(int milliseconds);
    void setMaxConnections(size_t max);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

// MLLP framing constants
namespace mllp {
    constexpr char START_BLOCK = 0x0B;
    constexpr char END_BLOCK = 0x1C;
    constexpr char CARRIAGE_RETURN = 0x0D;
    
    // Frame an HL7 message for MLLP transmission
    std::string frame(const std::string& message);
    
    // Unframe an MLLP message
    std::string unframe(const std::string& framed);
}

} // namespace medibridge
