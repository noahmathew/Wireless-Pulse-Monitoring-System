/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : server.cpp
    Summary : Receiving incoming Bluetooth data through an owned socket.
*/
/* Necessary Libraries/Preprocessors */
#include "server.h"
#include <charconv>
#include <cmath>
#include <cerrno>
#include <fcntl.h>
#include <locale>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/rfcomm.h>
/**********************************************************/

// Releasing receiver resources during destruction.
Server::~Server() {
    stop();
}
/**********************************************************/

// Starting a nonblocking Bluetooth listener.
bool Server::start() {
    // Reusing the listener with pairing and Bluetooth configuration handled externally.
    if (LISTENER_FILE_DESCRIPTOR != -1){
        return true;
    }

    // Creating and tracking a nonblocking RFCOMM socket with close-on-exec enabled.
    const int FILE_DESCRIPTOR = ::socket(AF_BLUETOOTH, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, BTPROTO_RFCOMM);

    if (FILE_DESCRIPTOR == -1){
        return false;
    }

    sockaddr_rc ADDRESS{}; // Initializing the local Bluetooth binding address.
    ADDRESS.rc_family = AF_BLUETOOTH;

    // Selecting RFCOMM channel 1 on all local adapters.
    ADDRESS.rc_channel = 1;

    // Binding and listening while releasing the socket on either failure.
    if (::bind(FILE_DESCRIPTOR, reinterpret_cast<const sockaddr*>(&ADDRESS), sizeof(ADDRESS)) == -1 || ::listen(FILE_DESCRIPTOR, 1) == -1) { 
        ::close(FILE_DESCRIPTOR);
        return false;
    }

    // Retaining ownership of the successfully opened listener.
    LISTENER_FILE_DESCRIPTOR = FILE_DESCRIPTOR;
    return true;
}
/**********************************************************/

// Closing both sockets and clearing receiver state.
void Server::stop() {
    disconnect();
    if (LISTENER_FILE_DESCRIPTOR != -1) {
        ::close(LISTENER_FILE_DESCRIPTOR);
        LISTENER_FILE_DESCRIPTOR = -1;
    }
}
/**********************************************************/

// Receiving one validated packet into sample without blocking the caller.
bool Server::try_receive(PulseSample& sample) {
    // Skipping reception while the listener is inactive.
    if (LISTENER_FILE_DESCRIPTOR == -1) return false;

    if (CLIENT_FILE_DESCRIPTOR == -1) {
        const int client = ::accept(LISTENER_FILE_DESCRIPTOR, nullptr, nullptr); // Accepting a pending client socket.
        if (client == -1) return false;
        const int flags = ::fcntl(client, F_GETFL, 0); // Reading the client's current socket flags.
        // Enabling nonblocking reads and closing the socket on configuration failure.
        if (flags == -1 || ::fcntl(client, F_SETFL, flags | O_NONBLOCK) == -1
            || ::fcntl(client, F_SETFD, FD_CLOEXEC) == -1) {
            ::close(client);
            return false;
        }
        // Retaining ownership of the configured client socket.
        CLIENT_FILE_DESCRIPTOR = client;
    }

    // Bounding processing even during continuous invalid input.
    std::size_t budget = 4096; // Counting the remaining bytes allowed in this call.
    while (budget != 0) {
        if (BUFFER_POSITION == BUFFER_SIZE) {

            // Reading the next chunk and recording its byte count or error status.
            const auto count = ::recv(CLIENT_FILE_DESCRIPTOR, BUFFER.data(), BUFFER.size(), 0);

            // Clearing client state after an orderly disconnect.
            if (count == 0) {
                disconnect();
                return false;
            }
            // Retaining the connection on temporary errors and closing it on other errors.
            if (count < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                    disconnect();
                return false;
            }

            // Resetting the read position for the newly received bytes.
            BUFFER_POSITION = 0;
            BUFFER_SIZE = static_cast<std::size_t>(count);
        }

        const char byte = BUFFER[BUFFER_POSITION++]; // Consuming the next buffered byte.
        budget--;

        if (byte == '\n') {

            const bool valid = !discard_line_ && parse_sample(sample); // Recording completed-line validation.

            // Resetting line state before returning a valid sample or continuing reception.
            line_size_ = 0;
            discard_line_ = false;

            if (valid){
                return true;
            }

        } else if (!discard_line_) {

            // Discarding oversized lines through the next newline.
            if (line_size_ == PACKET.size() - 1) {
                discard_line_ = true;
            } else {
                // Appending a byte to the incomplete packet.
                PACKET[line_size_++] = byte;
            }

        }
    }
    return false;
}
/**********************************************************/

// Parsing and validating the buffered packet before updating sample.
bool Server::parse_sample(PulseSample& sample) {

    const char* begin = PACKET.data(); // Marking the beginning of the packet text.
    const char* end = begin + line_size_; // Marking the exclusive end of the packet text.
    PulseSample candidate; // Holding parsed values until validation succeeds.

    // Removing an optional carriage return from the parsing range.
    if (end != begin && end[-1] == '\r'){
        end--;
    } 

    const std::from_chars_result timestamp_result = std::from_chars(begin, end, candidate.timestamp_ms);

    // Rejecting invalid timestamps or a missing comma separator.
    if (timestamp_result.ec != std::errc{} || timestamp_result.ptr == end || *timestamp_result.ptr != ','){
        return false;
    }

    std::istringstream amplitude(std::string(timestamp_result.ptr + 1, end)); // Reading the amplitude field as decimal text.

    // Keeping the wire decimal separator independent of the GUI's locale.
    amplitude.imbue(std::locale::classic());
    amplitude >> std::noskipws >> candidate.amplitude;

    // Rejecting malformed amplitudes, nonfinite values, and non-increasing timestamps.
    if (amplitude.fail() || amplitude.peek() != std::char_traits<char>::eof() || !std::isfinite(candidate.amplitude) || (have_timestamp_ && candidate.timestamp_ms <= last_timestamp_)){
        return false;
    }

    // Retaining the accepted timestamp and publishing the validated sample.
    last_timestamp_ = candidate.timestamp_ms;
    have_timestamp_ = true;
    sample = candidate;
    return true;
}
/**********************************************************/
// Closing the connected client and resetting its buffered data.
void Server::disconnect() {

    if (CLIENT_FILE_DESCRIPTOR != -1) {
        ::close(CLIENT_FILE_DESCRIPTOR);
        CLIENT_FILE_DESCRIPTOR = -1;
    }

    // Clearing partial packets and timestamp history before the next connection.
    BUFFER_POSITION = 0;
    BUFFER_SIZE = 0;
    line_size_ = 0;
    discard_line_ = false;
    have_timestamp_ = false;
    last_timestamp_ = 0;

}
/* EOF */
