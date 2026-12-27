#include "app/FileSharing.h"

#include "app/GameFinder.h"
#include "app/KeptFiles.h"
#include "data/Sha256.h"
#include "platform/Platform.h"

#include <algorithm>

namespace reborn::app
{

using data::ShareEnd;
using net::Sharing;

namespace
{
constexpr uint64_t kAddressesEvery = 15000; // ms: another Wi-Fi is found out so

uint32_t now()
{
    return static_cast<uint32_t>(platform::milliseconds());
}

uint32_t percentOf(uint32_t done, uint32_t size)
{
    return size == 0 ? 0 : static_cast<uint32_t>(uint64_t{done} * 100 / size);
}

menu::Words<21> addressOf(const net::Address& at)
{
    menu::Words<21> words;
    for (size_t i = 0; i < at.ip.size(); ++i)
    {
        words.add(i == 0 ? "" : ".").number(at.ip[i]);
    }
    return words;
}

// This device's addresses: the one of --net-address alone when it is given.
size_t addresses(const Options& options, platform::NetAddress& at, std::span<std::array<uint8_t, 4>> own)
{
    if (!options.netAddress.empty() && platform::lookUpAddress(options.netAddress.c_str(), at.ip))
    {
        own[0] = at.ip;
        return 1;
    }
    return platform::ownAddresses(own);
}
} // namespace

bool FileSharing::open(const Options& options, bool listens)
{
    platform::NetAddress at;
    socket_.ownCount = addresses(options, at, socket_.own);
    addressesAt_ = platform::milliseconds();
    at.port = listens ? net::kSharingPort : uint16_t{0}; // one that only looks for others needs no port of its own
    bool opened = socket_.socket.open(at);
    if (!opened && listens)
    {
        // Another program has it (a second one of these): this one can look for others, but is not found.
        const std::string reason = socket_.socket.error();
        at.port = 0;
        opened = socket_.socket.open(at);
        if (opened)
        {
            platform::log(("Other devices do not find this one to share with: " + reason).c_str());
        }
    }
    if (!opened)
    {
        platform::log((std::string("Nothing can be shared on the network: ") + socket_.socket.error()).c_str());
        return false;
    }
    device_ = device_ != 0 ? device_ : numberByChance();
    sharing_.begin(socket_, std::span(socket_.own).first(socket_.ownCount), device_);
    return true;
}

void FileSharing::close()
{
    sharing_.end();
    socket_.socket.close();
    room_ = {};
    shown_ = Sharing::Getting::Nothing;
}

void FileSharing::stop(menu::Menu& menu)
{
    if (shown_ == Sharing::Getting::Asked || shown_ == Sharing::Getting::Going)
    {
        menu.shareQuestion().close();
    }
    close();
    page_ = false;
    failed_ = false;
}

bool FileSharing::look(const Turn& turn, const Options& options, menu::Menu& menu)
{
    const bool page = turn.menu && menu.page() == menu::MenuPage::Share;
    const bool entered = page && !page_;
    page_ = page;
    failed_ = failed_ && !entered;
    // A device that slept has a dead socket; one carried elsewhere has other addresses.
    again_ = again_ || (turn.seen && !seen_);
    seen_ = turn.seen;
    if (!turn.menu || (!turn.listens && !page))
    {
        if (sharing_.isOpen())
        {
            stop(menu);
            return true;
        }
        return false;
    }
    const uint64_t time = platform::milliseconds();
    if (sharing_.isOpen() && !sharing_.busy() && (entered || time - addressesAt_ >= kAddressesEvery))
    {
        addressesAt_ = time;
        platform::NetAddress at;
        std::array<std::array<uint8_t, 4>, 16> own{};
        const size_t count = addresses(options, at, own);
        again_ =
            again_ || !std::ranges::equal(std::span(own).first(count), std::span(socket_.own).first(socket_.ownCount));
    }
    if (again_ && !sharing_.busy())
    {
        again_ = false;
        close();
    }
    bool changed = entered;
    if (!sharing_.isOpen())
    {
        if (failed_)
        {
            return changed;
        }
        failed_ = !open(options, turn.listens);
        changed = true;
        if (failed_)
        {
            menu.sharePage().setDevices({}, false);
            return changed;
        }
    }
    sharing_.setName(turn.callsign.empty() ? std::string_view(platform::deviceKind()) : turn.callsign);
    sharing_.setTakes(turn.listens);
    if (page && !sharing_.looks())
    {
        sharing_.lookFor(numberByChance(), now());
        changed = true;
    }
    else if (!page && sharing_.looks())
    {
        sharing_.lookNoMore();
        sharing_.giveUp(); // the page was left
        gives_ = false;
        bytes_ = {};
    }
    changed = sharing_.look(now()) || changed;
    if (page && changed)
    {
        giveDevices(menu);
        giveStep(menu);
    }
    return question(turn, menu) || changed;
}

void FileSharing::giveDevices(menu::Menu& menu) const
{
    std::array<menu::ShareDevice, menu::SharePage::kMaxDevices> shown;
    size_t count = 0;
    for (const Sharing::Device& device : sharing_.devices())
    {
        if (count < shown.size())
        {
            shown[count].name.add(device.name.view());
            shown[count].address = addressOf(device.at);
            ++count;
        }
    }
    // Its own address alone (127.0.0.1) is no network.
    const bool network =
        std::any_of(socket_.own.begin(), socket_.own.begin() + static_cast<ptrdiff_t>(socket_.ownCount),
                    [&](const std::array<uint8_t, 4>& ip) { return ip[0] != 127 || socket_.ownCount == 1; });
    menu.sharePage().setDevices(std::span(shown).first(count), network);
}

void FileSharing::giveStep(menu::Menu& menu) const
{
    if (!gives_)
    {
        return;
    }
    const Sharing::Outgoing& out = sharing_.outgoing();
    const menu::ShareStep step = out.state == Sharing::Sending::Offered ? menu::ShareStep::Offered
                                 : out.state == Sharing::Sending::Asked ? menu::ShareStep::Asked
                                 : out.state == Sharing::Sending::Going ? menu::ShareStep::Going
                                 : out.state == Sharing::Sending::Ended ? menu::ShareStep::Ended
                                                                        : menu::ShareStep::Nothing;
    menu.sharePage().setStep(step, out.name.view(), percentOf(out.done, out.file.size), out.end);
}

// The question follows what comes; true when it is another.
bool FileSharing::question(const Turn& turn, menu::Menu& menu)
{
    using Getting = Sharing::Getting;
    const Sharing::Incoming& in = sharing_.incoming();
    menu::ShareQuestion& asked = menu.shareQuestion();
    switch (in.state)
    {
    case Getting::Nothing:
        shown_ = Getting::Nothing;
        return false;
    case Getting::Asked:
    {
        if (shown_ == Getting::Asked || asked.isOpen())
        {
            return false; // what came of the file before is read first; the other one waits
        }
        menu::ShareFile file;
        file.kind = in.file.kind;
        file.size = in.file.size;
        // As it would be called here.
        file.name.add(data::safeFileName(in.file.name.view(), in.file.kind).name());
        file.title.add(in.file.title.view().empty() ? file.name.text() : in.file.title.view());
        asked.ask(in.name.view(), addressOf(in.from).text(), file);
        shown_ = Getting::Asked;
        platform::log(("Asked whether to keep " + std::string(file.name.text()) + " from " +
                       std::string(addressOf(in.from).text()))
                          .c_str());
        return true;
    }
    case Getting::Going:
    {
        const uint32_t percent = percentOf(in.done, in.file.size);
        const bool changed = shown_ != Getting::Going || percent != percent_;
        shown_ = Getting::Going;
        percent_ = percent;
        if (changed)
        {
            asked.going(percent);
        }
        return changed;
    }
    case Getting::Whole:
    {
        const KeptFile kept = keepFile(turn.playerFolder, in.file.kind, in.file.name.view(), room_);
        sharing_.written(kept.end, now());
        room_ = {};
        kept_ = kept_ || kept.end == ShareEnd::Kept;
        asked.ended(kept.end, kept.path);
        shown_ = Getting::Ended;
        return true;
    }
    case Getting::Ended:
        if (shown_ == Getting::Ended)
        {
            return false;
        }
        if (shown_ == Getting::Nothing)
        {
            sharing_.seen(); // it ended before anybody was asked: another question was open
            return false;
        }
        room_ = {};
        asked.ended(in.end, {});
        shown_ = Getting::Ended;
        return true;
    }
    return false;
}

void FileSharing::hold(std::vector<uint8_t> bytes)
{
    sharing_.giveUp(); // of the file before
    gives_ = false;
    bytes_ = std::move(bytes);
}

void FileSharing::send(const menu::Menu& menu)
{
    const menu::ShareDevice& chosen = menu.sharePage().device();
    for (const Sharing::Device& device : sharing_.devices())
    {
        if (addressOf(device.at).text() != chosen.address.text() || device.name.view() != chosen.name.text())
        {
            continue;
        }
        const menu::ShareFile& file = menu.sharePage().file();
        net::SharedFile told;
        told.kind = file.kind;
        told.size = static_cast<uint32_t>(bytes_.size());
        told.digest = data::Sha256::of(bytes_);
        told.name.set(file.name.text());
        told.title.set(file.title.text());
        const uint64_t share = uint64_t{numberByChance()} << 32 | numberByChance();
        gives_ = sharing_.offer(device, told, bytes_, share, now()) || gives_;
        platform::log(
            ("Offered " + std::string(file.name.text()) + " to " + std::string(chosen.address.text())).c_str());
        return;
    }
}

void FileSharing::take(menu::ShareAsk ask, menu::Menu& menu)
{
    using menu::ShareAsk;
    switch (ask)
    {
    case ShareAsk::Nothing:
    case ShareAsk::System: // the window's own
    case ShareAsk::Leave:
        break;
    case ShareAsk::Send:
        send(menu);
        break;
    case ShareAsk::Cancel:
        sharing_.giveUp();
        break;
    case ShareAsk::Keep:
        if (sharing_.incoming().state == Sharing::Getting::Asked)
        {
            room_.assign(sharing_.incoming().file.size, 0);
            sharing_.keep(room_, now());
        }
        break;
    case ShareAsk::Refuse:
    case ShareAsk::Stop:
        sharing_.refuse(now());
        sharing_.stop(now());
        room_ = {};
        sharing_.seen();
        shown_ = Sharing::Getting::Nothing;
        break;
    case ShareAsk::Show:
    case ShareAsk::Close:
        sharing_.seen();
        shown_ = Sharing::Getting::Nothing;
        break;
    }
    giveStep(menu);
}

bool FileSharing::takeKept()
{
    const bool kept = kept_;
    kept_ = false;
    return kept;
}

} // namespace reborn::app
