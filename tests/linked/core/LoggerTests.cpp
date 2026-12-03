#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <sstream>
#include <string>
#include <thread>

#include <spdlog/sinks/ostream_sink.h>

namespace internal = f4cf::logger::internal;

namespace
{
    /**
     * Puts a logger that writes "<level> <message>" lines into a string in place of the process's, at the given level,
     * and the process's back when it ends.
     */
    class CapturedLog
    {
    public:
        explicit CapturedLog(const spdlog::level::level_enum level)
            : _previous(internal::_logger),
              _previousLevel(internal::_logLevel)
        {
            const auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(_out);
            sink->set_pattern("%l %v");
            internal::_logger = std::make_shared<spdlog::logger>("CAPTURED", sink);
            internal::_logger->set_level(level);
        }

        ~CapturedLog()
        {
            internal::_logger = _previous;
            internal::_logLevel = _previousLevel;
        }

        CapturedLog(const CapturedLog&) = delete;
        CapturedLog& operator=(const CapturedLog&) = delete;

        [[nodiscard]] std::string text() const
        {
            return _out.str();
        }

    private:
        std::ostringstream _out;
        std::shared_ptr<spdlog::logger> _previous;
        int _previousLevel;
    };

    /**
     * Sample a message of a format made at runtime, which is freed when this returns.
     */
    void sampleRuntimeFormat(const std::string& name, const int value)
    {
        const std::string format = "Runtime format '" + name + "' = {}";
        f4cf::logger::sampleInfo(60'000, fmt::runtime(format), value);
    }

    std::size_t countOf(const std::string& text, const std::string& part)
    {
        std::size_t count = 0;
        for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) {
            ++count;
        }
        return count;
    }
}

TEST_CASE("sampleInfo: a format made at runtime is sampled by its text after its string is gone")
{
    const CapturedLog log(spdlog::level::info);

    sampleRuntimeFormat("loggerTestsA", 1);
    sampleRuntimeFormat("loggerTestsA", 2);
    sampleRuntimeFormat("loggerTestsB", 3);

    const auto text = log.text();
    CHECK(countOf(text, "'loggerTestsA'") == 1);
    CHECK(text.find("'loggerTestsA' = 1") != std::string::npos);
    CHECK(countOf(text, "'loggerTestsB'") == 1);
}

TEST_CASE("sampleDebug, sampleWarn: log at their level, and nothing while it is off")
{
    {
        const CapturedLog log(spdlog::level::warn);
        f4cf::logger::sampleWarn(5000, "loggerTests warn sample {}", 1);
        f4cf::logger::sampleInfo("loggerTests info sample while off {}", 1);
        CHECK(log.text().starts_with("warning loggerTests warn sample 1"));
        CHECK(log.text().find("info") == std::string::npos);
    }
    {
        const CapturedLog log(spdlog::level::debug);
        f4cf::logger::sampleDebug("loggerTests debug sample {}", 1);
        CHECK(log.text().starts_with("debug loggerTests debug sample 1"));
    }
    {
        const CapturedLog log(spdlog::level::info);
        f4cf::logger::sampleDebug("loggerTests debug sample while off {}", 1);
        CHECK(log.text().empty());
    }
}

TEST_CASE("sampleInfo: the next message logged says how many were dropped since the last")
{
    using namespace std::chrono_literals;
    const CapturedLog log(spdlog::level::info);

    for (int i = 1; i <= 3; ++i) {
        f4cf::logger::sampleInfo(200, "loggerTests dropped count {}", i);
    }
    std::this_thread::sleep_for(250ms);
    f4cf::logger::sampleInfo(200, "loggerTests dropped count {}", 4);

    const auto text = log.text();
    CHECK(text.find("info loggerTests dropped count 1") != std::string::npos);
    CHECK(text.find("loggerTests dropped count 1 (") == std::string::npos);
    CHECK(text.find("info loggerTests dropped count 4 (+2 more since the last)") != std::string::npos);
}

TEST_CASE("sampleWarn: a SampleKey samples each key of one format at its own rate")
{
    const CapturedLog log(spdlog::level::info);

    for (const auto* client : { "loggerTestsClientA", "loggerTestsClientB", "loggerTestsClientA" }) {
        f4cf::logger::sampleWarn(f4cf::logger::SampleKey(std::string(client)), 60'000, "loggerTests client '{}' refused", client);
    }
    f4cf::logger::sampleWarn(60'000, "loggerTests client '{}' refused", "no key");

    const auto text = log.text();
    CHECK(countOf(text, "'loggerTestsClientA'") == 1);
    CHECK(countOf(text, "'loggerTestsClientB'") == 1);
    CHECK(countOf(text, "'no key'") == 1);
}

TEST_CASE("setLogLevelAndPattern: a level out of 0 to 6 is info, with a warning")
{
    const CapturedLog log(spdlog::level::trace);
    internal::_logLevel = -1;

    f4cf::logger::setLogLevelAndPattern(99, internal::_logPattern);
    CHECK(internal::_logger->level() == spdlog::level::info);
    CHECK(log.text().find("warning iLogLevel 99 is not one of 0 (trace) to 6 (off)") != std::string::npos);

    f4cf::logger::setLogLevelAndPattern(6, internal::_logPattern);
    CHECK(internal::_logger->level() == spdlog::level::off);
}
