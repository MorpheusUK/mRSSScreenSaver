// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 MorpheusUK. All Rights Reserved.

#include "mrss/policy.hpp"
#include "mrss/motion.hpp"
#include <gtest/gtest.h>
#include <array>
#include <set>

using namespace mrss;
using namespace std::chrono;
TEST(PanZoom, FocusBoxesStayInsideImageAndCoverFrame)
{
    for (auto dimensions : {std::array<float, 2>{4000, 3000}, {3000, 4000}, {6000, 800}, {320, 240}})
        for (bool fill : {false, true})
            for (unsigned sequence = 0; sequence < 4; ++sequence)
                for (int step = 0; step <= 100; ++step)
                {
                    const auto v =
                        panZoomView(dimensions[0], dimensions[1], 1920, 1080, fill, step / 100.f, sequence);
                    EXPECT_GE(v.source.x, -.001f);
                    EXPECT_GE(v.source.y, -.001f);
                    EXPECT_LE(v.source.x + v.source.width, dimensions[0] + .001f);
                    EXPECT_LE(v.source.y + v.source.height, dimensions[1] + .001f);
                    EXPECT_LE(v.destination.x, v.clip.x + .01f);
                    EXPECT_LE(v.destination.y, v.clip.y + .01f);
                    EXPECT_GE(v.destination.x + v.destination.width, v.clip.x + v.clip.width - .01f);
                    EXPECT_GE(v.destination.y + v.destination.height, v.clip.y + v.clip.height - .01f);
                    EXPECT_NEAR(v.destination.width / dimensions[0], v.destination.height / dimensions[1],
                                .001f);
                }
}
TEST(PanZoom, MotionIncludesHorizontalPanAndZoomInBothDirections)
{
    for (unsigned sequence = 0; sequence < 4; ++sequence)
    {
        const auto a = panZoomView(4000, 3000, 1920, 1080, false, 0, sequence);
        const auto b = panZoomView(4000, 3000, 1920, 1080, false, 1, sequence);
        const float delta = (b.source.x + b.source.width / 2) - (a.source.x + a.source.width / 2);
        EXPECT_GT(delta * ((sequence & 1) ? -1 : 1), 50);
        EXPECT_GT((a.source.width - b.source.width) * ((sequence & 2) ? -1 : 1), 50);
        EXPECT_FLOAT_EQ(a.clip.x, b.clip.x);
        EXPECT_FLOAT_EQ(a.clip.height, b.clip.height);
    }
}
TEST(PanZoom, ProgressIsBoundedAndEasesAtEndpoints)
{
    const auto start = panZoomView(4000, 3000, 1920, 1080, true, 0, 0);
    const auto before = panZoomView(4000, 3000, 1920, 1080, true, -1, 0);
    const auto near = panZoomView(4000, 3000, 1920, 1080, true, .001f, 0);
    EXPECT_FLOAT_EQ(start.source.x, before.source.x);
    EXPECT_NEAR(start.source.width, near.source.width, .01f);
    EXPECT_EQ(panZoomView(0, 3000, 1920, 1080, true, 0, 0).destination.width, 0);
}
namespace
{
Time at(int y, unsigned m, unsigned d)
{
    return sys_days(year(y) / month(m) / day(d));
}
std::span<const std::byte> bytes(std::string_view s)
{
    return {reinterpret_cast<const std::byte *>(s.data()), s.size()};
}
} // namespace
TEST(Defaults, AgreedValues)
{
    Defaults d;
    EXPECT_EQ(d.displaySeconds, 10u);
    EXPECT_EQ(d.transitionSeconds, 2u);
    EXPECT_EQ(d.refreshHours, 24u);
    EXPECT_EQ(d.cacheBytes, 50ULL * 1024 * 1024);
    EXPECT_EQ(d.simultaneousDownloads, 4u);
    EXPECT_FALSE(d.allowMature);
}
TEST(Urls, HttpsDefaultAndHttpOverride)
{
    EXPECT_TRUE(validateUrl(L"https://example.com/feed?token=abc", false).url);
    EXPECT_FALSE(validateUrl(L"http://example.com/feed", false).url);
    EXPECT_TRUE(validateUrl(L"http://example.com/feed", true).url);
}
TEST(Urls, RefuseCredentialsAndOtherSchemes)
{
    for (auto url : {L"https://user:pass@example.com/", L"https://@example.com/", L"file:///C:/image.jpg",
                     L"ftp://example.com/", L"https://example.com/\r\nheader", L"https://example.com\\evil/"})
        EXPECT_FALSE(validateUrl(url, true).url);
}
TEST(Urls, PreserveTokensButRedactDiagnostics)
{
    auto url = validateUrl(L"https://example.com/private/token?signature=secret", false);
    ASSERT_TRUE(url.url);
    EXPECT_EQ(url.url->original, L"https://example.com/private/token?signature=secret");
    auto diagnostic = redactUrl(url.url->original);
    EXPECT_EQ(diagnostic.find(L"secret"), std::wstring::npos);
    EXPECT_EQ(diagnostic.find(L"token"), std::wstring::npos);
    EXPECT_EQ(redactUrl(L"https://user:secret@example.com/"), L"[invalid URL redacted]");
}
TEST(Exclusions, LiteralCaseInsensitiveAndEmptyIgnored)
{
    const std::vector<std::wstring> p{L"", L"blur_", L"[draft]"};
    EXPECT_TRUE(excludedUrl(L"https://example.com/BLUR_photo.jpg", p));
    EXPECT_TRUE(excludedUrl(L"https://example.com/[draft].png", p));
    EXPECT_FALSE(excludedUrl(L"https://example.com/draft.png", p));
}
TEST(Age, BoundariesAndMissingDates)
{
    const auto now = at(2026, 11, 25);
    AgeLimit limit;
    EXPECT_TRUE(eligibleAge(now - days(7), now, limit));
    EXPECT_FALSE(eligibleAge(now - days(7) - seconds(1), now, limit));
    EXPECT_FALSE(eligibleAge({}, now, limit));
    EXPECT_FALSE(eligibleAge(now + hours(1), now, limit));
    limit.includeUndated = true;
    EXPECT_TRUE(eligibleAge({}, now, limit));
    limit.entireFeed = true;
    EXPECT_TRUE(eligibleAge(now - days(500), now, limit));
}
TEST(Age, CalendarMonthsClampAndKeepTimeOfDay)
{
    EXPECT_EQ(ageCutoff(at(2024, 3, 31) + hours(12), 1, AgeUnit::months), at(2024, 2, 29) + hours(12));
    EXPECT_EQ(ageCutoff(at(2025, 3, 31), 1, AgeUnit::months), at(2025, 2, 28));
    EXPECT_EQ(ageCutoff(at(2026, 1, 31), 2, AgeUnit::months), at(2025, 11, 30));
    EXPECT_THROW(ageCutoff(at(2026, 1, 1), 0, AgeUnit::days), std::invalid_argument);
}
TEST(Ratings, GlobalMatureGateAndUnratedPolicy)
{
    Defaults d;
    EXPECT_FALSE(eligibleRating(Rating::adult, d));
    EXPECT_TRUE(eligibleRating(Rating::unrated, d));
    d.excludeUnrated = true;
    EXPECT_FALSE(eligibleRating(Rating::unrated, d));
    EXPECT_FALSE(eligibleRating(Rating::unknown, d));
    d.allowMature = true;
    EXPECT_TRUE(eligibleRating(Rating::adult, d));
    EXPECT_TRUE(eligibleRating(Rating::unrestricted, d));
}
TEST(Timing, ExplicitOverrideAndValidation)
{
    Defaults d;
    FeedPolicy f;
    EXPECT_EQ(effectiveDisplaySeconds(d, f), 10u);
    f.displaySeconds = 25;
    EXPECT_EQ(effectiveDisplaySeconds(d, f), 25u);
    f.displaySeconds = 0;
    EXPECT_THROW(effectiveDisplaySeconds(d, f), std::invalid_argument);
}
TEST(Formats, RejectExecutablesDocumentsAndGenericMedia)
{
    for (auto s : {"MZexecutable", "%PDF-1.7", "<svg></svg>", "<html>image.jpg</html>"})
        EXPECT_FALSE(identifyImage(bytes(s)));
    EXPECT_FALSE(identifyImage(bytes(std::string_view("\0\0\0\x10"
                                                      "ftypisom\0\0\0\0",
                                                      16))));
}
TEST(Formats, RecogniseAllowlistedSignatures)
{
    EXPECT_EQ(identifyImage(bytes(std::string_view("\xff\xd8\xff", 3))), ImageFormat::jpeg);
    EXPECT_EQ(identifyImage(bytes(std::string_view("\x89PNG\r\n\x1a\n", 8))), ImageFormat::png);
    EXPECT_EQ(identifyImage(bytes("GIF89a")), ImageFormat::gif);
    EXPECT_EQ(identifyImage(bytes("BM")), ImageFormat::bmp);
    EXPECT_EQ(identifyImage(bytes(std::string_view("II\x2a\0", 4))), ImageFormat::tiff);
    EXPECT_EQ(identifyImage(bytes("RIFF1234WEBP")), ImageFormat::webp);
    EXPECT_EQ(identifyImage(bytes(std::string_view("\0\0\0\x10"
                                                   "ftypheic\0\0\0\0",
                                                   16))),
              ImageFormat::heif);
}
TEST(Shuffle, UniqueCycleAndNoBoundaryRepeat)
{
    Shuffle s(1234);
    s.reset(20);
    for (int cycle = 0; cycle < 5; ++cycle)
    {
        std::set<std::size_t> seen;
        for (int i = 0; i < 20; ++i)
        {
            auto item = s.next();
            ASSERT_TRUE(item);
            seen.insert(*item);
        }
        EXPECT_EQ(seen.size(), 20u);
    }
    s.reset(2);
    const auto a = s.next();
    const auto b = s.next();
    EXPECT_NE(a, b);
    EXPECT_NE(b, s.next());
}
TEST(Shuffle, EmptyAndSingleItem)
{
    Shuffle s(1);
    s.reset(0);
    EXPECT_FALSE(s.next());
    s.reset(1);
    EXPECT_EQ(s.next(), 0u);
    EXPECT_EQ(s.next(), 0u);
}
TEST(Shuffle, BalancedFeedsInterleaveWithoutRepeats)
{
    const std::vector<std::size_t> ids{0, 0, 0, 0, 1, 1};
    const auto order = balancedOrder(ids, 1234);
    ASSERT_EQ(order.size(), ids.size());
    EXPECT_EQ(std::set<std::size_t>(order.begin(), order.end()).size(), ids.size());
    EXPECT_NE(ids[order[0]], ids[order[1]]);
    EXPECT_NE(ids[order[2]], ids[order[3]]);
}
