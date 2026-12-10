/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : server.h
    Summary : Declaring the receiver for incoming Bluetooth data.
*/

#ifndef PULSE_MONITOR_SERVER_H
#define PULSE_MONITOR_SERVER_H

/* Necessary Libraries/Preprocessors */
#include <cstdint>
#include <array>
#include <cstddef>
/**********************************************************/

// Data Format: "timestamp_ms,amplitude\n" .
struct PulseSample {
    std::uint64_t timestamp_ms = 0; // Storing the acquisition time in milliseconds.
    double amplitude = 0.0; // Storing the signal amplitude in transmitter-defined units.
};

/* Class template for the Server receiver */
class Server {
public:
    // Initializing an inactive receiver.
    Server() = default;

    // Releasing all owned sockets during destruction.
    ~Server();

    // Preventing socket ownership duplication through construction.
    Server(const Server&) = delete;

    // Preventing socket ownership duplication through assignment.
    Server& operator=(const Server&) = delete;

    // Listening on RFCOMM channel 1 
    bool start();

    // Closing the listener and client and resetting the receiver state.
    void stop();

    // Receiving a complete, validated sample without blocking.
    // Preserving sample on false and retaining partial packets between calls.
    // sample: Receiving the validated acquisition timestamp and amplitude.
    bool try_receive(PulseSample& sample);

private:

    // Closing the client and clearing its packet and timestamp state.
    void disconnect();

    // Validating the buffered line and publishing a valid sample.
    // sample: Receiving parsed values only after successful validation.
    bool parse_sample(PulseSample& sample);

    int LISTENER_FILE_DESCRIPTOR = -1; // Tracking the listening socket; -1 indicates inactivity.
    int CLIENT_FILE_DESCRIPTOR = -1; // Tracking the connected socket; -1 indicates no client.


    std::array<char, 1024> BUFFER{}; // Buffering incoming socket bytes.
    std::array<char, 100> PACKET{}; // Accumulating the current packet line.

    std::size_t BUFFER_POSITION = 0; // Tracking the next unread buffer position.
    std::size_t BUFFER_SIZE = 0; // Counting the available bytes in the receive buffer.

    std::size_t line_size_ = 0; // Counting the accumulated packet bytes.

    bool discard_line_ = false; // Tracking an oversized line until its newline.
    bool have_timestamp_ = false; // Tracking the presence of a validated timestamp.
    
    std::uint64_t last_timestamp_ = 0; // Retaining the last accepted acquisition timestamp.
};
/**********************************************************/

#endif
/* EOF */
