// The network by the system's sockets: Winsock on Windows, POSIX elsewhere (.claude/docs/platform.md "The network").
#include "platform/UdpSocket.h"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
// clang-format off

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
// clang-format on
#include <vector>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace reborn::platform
{

namespace
{
#if defined(_WIN32)
using Handle = SOCKET;
using Length = int;

// Winsock started once, for the program's whole run.
bool started()
{
    static const bool ok = []
    {
        WSADATA data{};

        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();

    return ok;
}

int lastProblem()
{
    return WSAGetLastError();
}

void closeHandle(Handle handle)
{
    closesocket(handle);
}

constexpr Handle kNone = INVALID_SOCKET;
#else
using Handle = int;
using Length = socklen_t;

bool started()
{
    return true;
}

int lastProblem()
{
    return errno;
}

void closeHandle(Handle handle)
{
    ::close(handle);
}

constexpr Handle kNone = -1;
#endif

sockaddr_in systemAddress(const NetAddress& address)
{
    sockaddr_in out{};

    out.sin_family = AF_INET;
    out.sin_port = htons(address.port);
    std::memcpy(&out.sin_addr, address.ip.data(), address.ip.size());

    return out;
}

NetAddress netAddress(const sockaddr_in& address)
{
    NetAddress out;

    out.port = ntohs(address.sin_port);
    std::memcpy(out.ip.data(), &address.sin_addr, out.ip.size());

    return out;
}

// Puts an address among those found: the ones with a way out before the others, 127.x at the end.
struct Found
{
    std::span<std::array<uint8_t, 4>> into;
    size_t count = 0;
    size_t withWayOut = 0;
    std::array<uint8_t, 4> loopback{};

    void add(const std::array<uint8_t, 4>& ip, bool wayOut)
    {
        if (ip[0] == 127)
        {
            loopback = ip;
            return;
        }

        if (count == into.size())
        {
            return;
        }

        size_t at = count;

        if (wayOut)
        {
            for (; at > withWayOut; --at)
            {
                into[at] = into[at - 1];
            }

            ++withWayOut;
        }

        into[at] = ip;
        ++count;
    }

    size_t finish()
    {
        if (loopback[0] == 127 && count < into.size())
        {
            into[count++] = loopback;
        }

        return count;
    }
};
} // namespace

UdpSocket::~UdpSocket()
{
    close();
}

void UdpSocket::fail(const char* what)
{
    std::snprintf(error_.data(), error_.size(), "%s (error %d)", what, lastProblem());
}

bool UdpSocket::open(const NetAddress& at)
{
    close();

    if (!started())
    {
        fail("the system's network does not start");
        return false;
    }

    const Handle handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (handle == kNone)
    {
        fail("no socket");
        return false;
    }

#if defined(_WIN32)
    u_long on = 1;
    bool ok = ioctlsocket(handle, FIONBIO, &on) == 0;

    // Without it a datagram to a computer that does not listen makes the next receive fail (WSAECONNRESET).
    constexpr DWORD kConnectionReset = _WSAIOW(IOC_VENDOR, 12);
    BOOL report = FALSE;
    DWORD returned = 0;

    WSAIoctl(handle, kConnectionReset, &report, sizeof(report), nullptr, 0, &returned, nullptr, nullptr);
#else
    const int flags = fcntl(handle, F_GETFL, 0);
    bool ok = flags != -1 && fcntl(handle, F_SETFL, flags | O_NONBLOCK) == 0;
#endif

    const sockaddr_in wanted = systemAddress(at);

    ok = ok && ::bind(handle, reinterpret_cast<const sockaddr*>(&wanted), sizeof(wanted)) == 0;

    sockaddr_in given{};
    Length length = sizeof(given);

    ok = ok && ::getsockname(handle, reinterpret_cast<sockaddr*>(&given), &length) == 0;

    if (!ok)
    {
        std::array<char, 64> what{};

        std::snprintf(what.data(), what.size(), "the UDP port %u at %u.%u.%u.%u cannot be had",
                      static_cast<unsigned>(at.port), at.ip[0], at.ip[1], at.ip[2], at.ip[3]);
        fail(what.data());
        closeHandle(handle);

        return false;
    }

    socket_ = static_cast<uintptr_t>(handle);
    open_ = true;
    address_ = netAddress(given);

    return true;
}

void UdpSocket::close()
{
    if (open_)
    {
        closeHandle(static_cast<Handle>(socket_));
        open_ = false;
    }
}

bool UdpSocket::send(const NetAddress& to, std::span<const uint8_t> bytes)
{
    if (!open_)
    {
        return false;
    }

    const sockaddr_in address = systemAddress(to);
    const auto sent =
        ::sendto(static_cast<Handle>(socket_), reinterpret_cast<const char*>(bytes.data()),
                 static_cast<Length>(bytes.size()), 0, reinterpret_cast<const sockaddr*>(&address), sizeof(address));

    return sent >= 0 && static_cast<size_t>(sent) == bytes.size();
}

size_t UdpSocket::receive(NetAddress& from, std::span<uint8_t> into)
{
    // A problem of an earlier datagram's way is told by a receive: the next datagram is asked for then.
    for (int i = 0; open_ && i < 16; ++i)
    {
        sockaddr_in address{};
        Length length = sizeof(address);
        const auto size =
            ::recvfrom(static_cast<Handle>(socket_), reinterpret_cast<char*>(into.data()),
                       static_cast<Length>(into.size()), 0, reinterpret_cast<sockaddr*>(&address), &length);

        if (size > 0)
        {
            from = netAddress(address);
            return static_cast<size_t>(size);
        }

        if (size < 0)
        {
            const int problem = lastProblem();

#if defined(_WIN32)
            if (problem == WSAEMSGSIZE)
            {
                from = netAddress(address);
                return into.size();
            }

            if (problem != WSAECONNRESET && problem != WSAENETRESET)
#else
            if (problem != ECONNREFUSED && problem != EINTR)
#endif
            {
                return 0;
            }
        }
    }

    return 0;
}

size_t ownAddresses(std::span<std::array<uint8_t, 4>> into)
{
    Found found{into};

#if defined(_WIN32)
    if (!started())
    {
        return 0;
    }

    constexpr ULONG kFlags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                             GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_FRIENDLY_NAME;
    ULONG size = 16384;
    std::vector<uint8_t> room;
    ULONG result = ERROR_BUFFER_OVERFLOW;

    for (int i = 0; i < 4 && result == ERROR_BUFFER_OVERFLOW; ++i)
    {
        room.resize(size);
        result =
            GetAdaptersAddresses(AF_INET, kFlags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(room.data()), &size);
    }

    if (result != NO_ERROR)
    {
        return 0;
    }

    for (const auto* adapter = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(room.data()); adapter != nullptr;
         adapter = adapter->Next)
    {
        if (adapter->OperStatus != IfOperStatusUp)
        {
            continue;
        }

        for (const auto* address = adapter->FirstUnicastAddress; address != nullptr; address = address->Next)
        {
            if (address->Address.lpSockaddr->sa_family == AF_INET)
            {
                found.add(netAddress(*reinterpret_cast<const sockaddr_in*>(address->Address.lpSockaddr)).ip,
                          adapter->FirstGatewayAddress != nullptr);
            }
        }
    }
#else
    ifaddrs* list = nullptr;

    if (getifaddrs(&list) != 0)
    {
        return 0;
    }

    for (const ifaddrs* entry = list; entry != nullptr; entry = entry->ifa_next)
    {
        if (entry->ifa_addr != nullptr && entry->ifa_addr->sa_family == AF_INET && (entry->ifa_flags & IFF_UP) != 0)
        {
            sockaddr_in address{};

            std::memcpy(&address, entry->ifa_addr, sizeof(address));

            // The Wi-Fi and the cable (Apple's en0, ...) before what else there is (a phone's network, a tunnel).
            const bool local = (entry->ifa_flags & IFF_BROADCAST) != 0;

            found.add(netAddress(address).ip, local);
        }
    }

    freeifaddrs(list);
#endif

    return found.finish();
}

bool lookUpAddress(const char* name, std::array<uint8_t, 4>& ip)
{
    if (!started() || name == nullptr || name[0] == '\0')
    {
        return false;
    }

    addrinfo hints{};

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    addrinfo* list = nullptr;

    if (getaddrinfo(name, nullptr, &hints, &list) != 0 || list == nullptr)
    {
        return false;
    }

    sockaddr_in address{};

    std::memcpy(&address, list->ai_addr, sizeof(address));
    freeaddrinfo(list);
    ip = netAddress(address).ip;

    return true;
}

} // namespace reborn::platform
