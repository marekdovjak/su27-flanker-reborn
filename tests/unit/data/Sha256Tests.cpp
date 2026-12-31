// SHA-256 (src/data/Sha256.h) on the vectors of FIPS 180-4's examples and parts given in pieces of every size.
// Portable: it runs on Symbian too (tests/unit/Test.h).
#include "data/GameFiles.h"
#include "data/Sha256.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
std::span<const uint8_t> bytesOf(std::string_view text)
{
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

// Whether the digest's lowercase hexadecimal digits are the expected ones.
bool hexIs(const Sha256Digest& digest, std::string_view expected)
{
    std::array<char, 65> text;

    sha256ToHex(digest, text);

    return std::string_view(text.data(), 64) == expected;
}
} // namespace

TEST_CASE("sha256: the standard's vectors")
{
    CHECK(hexIs(Sha256::of(bytesOf("")), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK(hexIs(Sha256::of(bytesOf("abc")), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK(hexIs(Sha256::of(bytesOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")),
                "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    CHECK(hexIs(Sha256::of(bytesOf("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopq"
                                   "klmnopqrlmnopqrsmnopqrstnopqrstu")),
                "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1"));

    // A million times "a", given 1000 bytes at a time.
    std::array<uint8_t, 1000> thousand;

    thousand.fill('a');

    Sha256 hash;

    for (int i = 0; i < 1000; ++i)
    {
        hash.update(thousand);
    }

    CHECK(hexIs(hash.finish(), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
}

TEST_CASE("sha256: lengths around the block's end, given in pieces of every size")
{
    // 55, 56 and 64 bytes need one, two and two blocks of padding: each length up to 200, whole and in pieces.
    std::array<uint8_t, 200> bytes;

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        bytes[i] = static_cast<uint8_t>(i * 7 + 3);
    }

    int differences = 0;

    for (size_t length = 0; length <= bytes.size(); ++length)
    {
        const std::span<const uint8_t> whole(bytes.data(), length);
        const Sha256Digest expected = Sha256::of(whole);

        for (size_t piece = 1; piece <= 70; piece += (piece < 10 ? 1 : 13))
        {
            Sha256 hash;

            for (size_t at = 0; at < length; at += piece)
            {
                hash.update(whole.subspan(at, piece < length - at ? piece : length - at));
            }

            differences += hash.finish() == expected ? 0 : 1;
        }
    }

    CHECK(differences == 0);

    // The object starts again after finish.
    Sha256 hash;

    hash.update(bytesOf("abc"));
    (void)hash.finish();
    CHECK(hexIs(hash.finish(), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
}

TEST_CASE("sha256: digests from hexadecimal")
{
    const auto digest = sha256FromHex("BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");

    REQUIRE(digest.has_value());
    CHECK(*digest == Sha256::of(bytesOf("abc")));
    CHECK_FALSE(sha256FromHex("").has_value());
    CHECK_FALSE(sha256FromHex("ba7816bf").has_value());
    CHECK_FALSE(sha256FromHex("ga7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad").has_value());
}

TEST_CASE("game files: SCE 1.5 is known by FSIM.LBB and SU27.EXE")
{
    const auto files = sce15Files();

    REQUIRE(files.size() == 2);
    CHECK(files[0].name == "FSIM.LBB");
    CHECK(hexIs(files[0].sha256, "bb4725ce7e5a9a170a430bb5e9d46b3f7764bd412ec414fe1053957c6446d01a"));
    CHECK(files[1].name == "SU27.EXE");
    CHECK(hexIs(files[1].sha256, "2a2b35a5c9c543aeb818926e4c4d9dff4deb92efa82d36f2cf31e7509747341f"));
}
