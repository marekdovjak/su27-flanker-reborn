#include "net/PlayersNews.h"

#include "net/Session.h"
#include "sim/Aircraft.h"
#include "sim/RemoteAircraft.h"
#include "sim/World.h"

namespace reborn::net
{

bool PlayersNews::nameOf(uint8_t player, const sim::World& world, Player& into)
{
    // The callsign comes with the state of the player's own aircraft; those of its flight have none.
    for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        const sim::RemoteAircraft* const aircraft = object->remoteAircraft();

        if (aircraft == nullptr || (object->id >> 12) != player)
        {
            continue;
        }

        size_t length = 0;
        bool letters = false;

        for (const char c : aircraft->nameText())
        {
            if (length < into.name.size())
            {
                into.name[length++] = c;
                letters = letters || c != ' ';
            }
        }

        if (letters)
        {
            into.nameLength = length;
            return true;
        }
    }

    return false;
}

void PlayersNews::add(const Player& player, bool joined)
{
    if (newsCount_ < news_.size())
    {
        news_[newsCount_++] = {joined, player.name, player.nameLength};
    }
}

void PlayersNews::say(std::string_view text)
{
    for (const char c : text)
    {
        if (length_ < words_.size())
        {
            words_[length_++] = c;
        }
    }
}

void PlayersNews::clear()
{
    length_ = 0;
    told_ = false;
}

bool PlayersNews::look(const Session& session, const sim::World& world, uint32_t nowMs)
{
    if (!session.isHost() || session.plays() || session.stage() != Session::Stage::Flying)
    {
        clear();
        return false;
    }

    bool anybody = false;

    for (uint8_t number = 1; number < kPlayers; ++number)
    {
        Player& player = players_[number];

        if (!session.flies(number))
        {
            if (player.known)
            {
                add(player, false);
            }

            player = {};

            continue;
        }

        if (!player.in)
        {
            player.in = true;
            player.since = nowMs;
        }

        if (!player.known && (nameOf(number, world, player) || nowMs - player.since >= kNameWait))
        {
            player.known = true;
            add(player, true);
        }

        anybody = anybody || player.known;
    }

    if (told_ && nowMs - toldAt_ < (newsCount_ != 0 ? kToldLeast : kTold))
    {
        return false;
    }

    clear();

    if (newsCount_ == 0)
    {
        if (!anybody)
        {
            say("Waiting for a player");
        }

        return false;
    }

    const News news = news_[0];

    --newsCount_;

    for (size_t i = 0; i < newsCount_; ++i)
    {
        news_[i] = news_[i + 1];
    }

    say(news.nameLength != 0 ? std::string_view(news.name.data(), news.nameLength) : std::string_view("A player"));
    say(news.joined ? " joined" : " left");
    told_ = true;
    toldAt_ = nowMs;

    return true;
}

} // namespace reborn::net
