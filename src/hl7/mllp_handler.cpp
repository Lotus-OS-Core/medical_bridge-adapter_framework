#include "medibridge/hl7/mllp_handler.hpp"
#include "medibridge/core/logger.hpp"
#include <boost/asio.hpp>
#include <thread>
#include <atomic>

namespace medibridge {

using boost::asio::ip::tcp;

namespace mllp {
    std::string frame(const std::string& message) {
        std::string framed;
        framed += START_BLOCK;
        framed += message;
        framed += END_BLOCK;
        framed += CARRIAGE_RETURN;
        return framed;
    }
    
    std::string unframe(const std::string& framed) {
        if (framed.empty()) return "";
        
        size_t start = 0;
        size_t end = framed.size();
        
        // Skip start block
        if (framed[0] == START_BLOCK) {
            start = 1;
        }
        
        // Find end block
        for (size_t i = start; i < framed.size(); ++i) {
            if (framed[i] == END_BLOCK) {
                end = i;
                break;
            }
        }
        
        return framed.substr(start, end - start);
    }
}

struct MLLPHandler::Impl {
    HL7Config config;
    boost::asio::io_context io_context;
    std::unique_ptr<tcp::acceptor> acceptor;
    std::atomic<bool> running{false};
    std::thread server_thread;
    
    MessageCallback message_callback;
    int timeout_ms = 30000;
    size_t max_connections = 10;
    
    void handleClient(tcp::socket socket) {
        try {
            std::string buffer;
            bool in_message = false;
            
            while (running) {
                std::array<char, 4096> recv_buffer;
                boost::system::error_code ec;
                
                size_t len = socket.read_some(boost::asio::buffer(recv_buffer), ec);
                
                if (ec == boost::asio::error::eof) {
                    break;
                } else if (ec) {
                    throw boost::system::system_error(ec);
                }
                
                buffer.append(recv_buffer.data(), len);
                
                // Look for complete MLLP message
                size_t start_pos = buffer.find(mllp::START_BLOCK);
                if (start_pos != std::string::npos) {
                    size_t end_pos = buffer.find(mllp::END_BLOCK, start_pos);
                    if (end_pos != std::string::npos) {
                        // Extract message
                        std::string raw_msg = buffer.substr(start_pos + 1, end_pos - start_pos - 1);
                        
                        // Remove processed data from buffer
                        buffer = buffer.substr(end_pos + 2); // +2 for END_BLOCK and CR
                        
                        // Parse and handle
                        HL7Message msg(raw_msg);
                        
                        if (msg.isValid()) {
                            MB_LOG_INFO("Received HL7: " + msg.getMessageType());
                            
                            HL7Message response = msg.createACK(true);
                            
                            if (message_callback) {
                                response = message_callback(msg);
                            }
                            
                            // Send response
                            std::string framed_response = mllp::frame(response.build());
                            boost::asio::write(socket, boost::asio::buffer(framed_response));
                            
                        } else {
                            MB_LOG_WARN("Invalid HL7 message: " + msg.getValidationError());
                            
                            HL7Message nack = msg.createACK(false, msg.getValidationError());
                            std::string framed = mllp::frame(nack.build());
                            boost::asio::write(socket, boost::asio::buffer(framed));
                        }
                    }
                }
            }
            
        } catch (const std::exception& e) {
            MB_LOG_ERROR("MLLP client error: " + std::string(e.what()));
        }
    }
    
    void serverLoop() {
        while (running) {
            try {
                tcp::socket socket(io_context);
                acceptor->accept(socket);
                
                std::thread(&Impl::handleClient, this, std::move(socket)).detach();
                
            } catch (const std::exception& e) {
                if (running) {
                    MB_LOG_ERROR("MLLP accept error: " + std::string(e.what()));
                }
            }
        }
    }
};

MLLPHandler::MLLPHandler(const HL7Config& config) 
    : pImpl(std::make_unique<Impl>()) {
    pImpl->config = config;
}

MLLPHandler::~MLLPHandler() {
    stopServer();
}

void MLLPHandler::setMessageCallback(MessageCallback cb) {
    pImpl->message_callback = std::move(cb);
}

Result<bool> MLLPHandler::startServer() {
    try {
        pImpl->acceptor = std::make_unique<tcp::acceptor>(
            pImpl->io_context,
            tcp::endpoint(tcp::v4(), pImpl->config.listen_port)
        );
        
        pImpl->running = true;
        pImpl->server_thread = std::thread(&Impl::serverLoop, pImpl.get());
        
        MB_LOG_INFO("MLLP server started on port " + std::to_string(pImpl->config.listen_port));
        
        return Result<bool>::Ok(true);
        
    } catch (const std::exception& e) {
        return Result<bool>::Fail(e.what());
    }
}

void MLLPHandler::stopServer() {
    if (pImpl->running) {
        pImpl->running = false;
        
        if (pImpl->acceptor) {
            pImpl->acceptor->close();
        }
        
        pImpl->io_context.stop();
        
        if (pImpl->server_thread.joinable()) {
            pImpl->server_thread.join();
        }
        
        MB_LOG_INFO("MLLP server stopped");
    }
}

bool MLLPHandler::isServerRunning() const {
    return pImpl->running;
}

Result<HL7Message> MLLPHandler::sendMessage(const ConnectionInfo& target, const HL7Message& message) {
    try {
        boost::asio::io_context io;
        tcp::socket socket(io);
        
        tcp::resolver resolver(io);
        auto endpoints = resolver.resolve(target.host, std::to_string(target.port));
        boost::asio::connect(socket, endpoints);
        
        // Send framed message
        std::string framed = mllp::frame(message.build());
        boost::asio::write(socket, boost::asio::buffer(framed));
        
        // Read response
        std::string response_buffer;
        std::array<char, 4096> recv_buffer;
        
        while (true) {
            boost::system::error_code ec;
            size_t len = socket.read_some(boost::asio::buffer(recv_buffer), ec);
            
            if (ec) break;
            
            response_buffer.append(recv_buffer.data(), len);
            
            // Check for complete message
            if (response_buffer.find(mllp::END_BLOCK) != std::string::npos) {
                break;
            }
        }
        
        std::string unframed = mllp::unframe(response_buffer);
        HL7Message response(unframed);
        
        return Result<HL7Message>::Ok(std::move(response));
        
    } catch (const std::exception& e) {
        return Result<HL7Message>::Fail(e.what());
    }
}

void MLLPHandler::sendMessageAsync(const ConnectionInfo& target, const HL7Message& message, SendCallback cb) {
    std::thread([this, target, message, cb]() {
        auto result = sendMessage(target, message);
        if (cb) {
            cb(std::move(result));
        }
    }).detach();
}

void MLLPHandler::setTimeout(int milliseconds) {
    pImpl->timeout_ms = milliseconds;
}

void MLLPHandler::setMaxConnections(size_t max) {
    pImpl->max_connections = max;
}

} // namespace medibridge
