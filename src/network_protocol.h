#ifndef VANGERS_NETWORK_PROTOCOL_H
#define VANGERS_NETWORK_PROTOCOL_H

namespace vangers::network {

// Frozen wire protocol used by the C++ client and the Rust server. Do not
// change these values without a coordinated server/protocol migration.
inline constexpr int kProtocolVersion = 6;
inline constexpr int kDefaultPort = 2197;

} // namespace vangers::network

#endif // VANGERS_NETWORK_PROTOCOL_H
