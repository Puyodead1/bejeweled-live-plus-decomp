// Runs the unit tests and compares the golden program's output with the C# reference.
//
// Desktop: prints to stdout; exit code 0 when everything passes. An optional argument names a file that also
// receives the report, and `--dump FILE` writes the C++ golden output there.
// Switch: shows a summary on the console and writes the full report to sdmc:/bj_runtime_tests.txt.
#include "test.h"

#include "cs/Text.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace bjtest {

namespace {
std::FILE* reportFile = nullptr;
int currentFailures = 0;
}  // namespace

std::vector<Case>& Registry()
{
    static std::vector<Case> cases;
    return cases;
}

void Log(const std::string& line)
{
#ifndef __SWITCH__
    std::printf("%s\n", line.c_str());
#endif
    if (reportFile) std::fprintf(reportFile, "%s\n", line.c_str());
}

void Fail(const char* file, int line, const std::string& message)
{
    const char* slash = std::strrchr(file, '/');
    const char* back = std::strrchr(file, '\\');
    if (back > slash) slash = back;
    Log("  FAIL " + std::string(slash ? slash + 1 : file) + ":" + std::to_string(line) + " " + message);
    ++currentFailures;
}

namespace {

std::vector<std::string> Lines(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

// Returns the number of differing lines.
int CompareGolden(const char* dumpPath)
{
    std::string actual;
    try
    {
        actual = RunGoldenCases();
    }
    catch (const cs::Ref<cs::Exception>& e)
    {
        const std::string& done = GoldenProgress();
        size_t lastLine = done.size() < 2 ? 0 : done.rfind('\n', done.size() - 2);
        Log("golden: threw " + e->ToString().ToUtf8() + " after " + std::to_string(Lines(done).size()) +
            " lines; last line: " + (lastLine == std::string::npos ? done : done.substr(lastLine + 1)));
        return 1;
    }
    if (dumpPath)
        if (std::FILE* f = std::fopen(dumpPath, "wb"))
        {
            std::fwrite(actual.data(), 1, actual.size(), f);
            std::fclose(f);
        }
    std::vector<std::string> want(kGoldenLines, kGoldenLines + kGoldenLineCount);
    auto got = Lines(actual);
    int diffs = 0;
    size_t n = std::max(want.size(), got.size());
    for (size_t i = 0; i < n; ++i)
    {
        std::string w = i < want.size() ? want[i] : std::string("<missing>");
        std::string g = i < got.size() ? got[i] : std::string("<missing>");
        if (w == g) continue;
        if (++diffs <= 60)
        {
            Log("golden line " + std::to_string(i + 1) + ":");
            Log("  want: " + w);
            Log("  got:  " + g);
        }
    }
    Log("golden: " + std::to_string(want.size()) + " lines, " + std::to_string(diffs) + " differ");
    return diffs;
}

}  // namespace

int RunAll(int& testsRun, int& testsFailed, int& goldenDiffs, const char* dumpPath)
{
    // Lazily created singletons would otherwise count as leaks of the first test that touches them.
    cs::Encoding::UTF8();
    cs::Encoding::Unicode();

    testsRun = testsFailed = 0;
    for (const Case& c : Registry())
    {
        currentFailures = 0;
        int64_t liveBefore = cs::Object::LiveObjects();
        try
        {
            c.fn();
        }
        catch (const cs::Ref<cs::Exception>& e)
        {
            Fail(c.name, 0, "unexpected exception: " + e->ToString().ToUtf8());
        }
        catch (const std::exception& e)
        {
            Fail(c.name, 0, std::string("unexpected std::exception: ") + e.what());
        }
        int64_t leaked = cs::Object::LiveObjects() - liveBefore;
        if (leaked != 0) Fail(c.name, 0, "leaked " + std::to_string(leaked) + " objects");
        ++testsRun;
        if (currentFailures > 0)
        {
            ++testsFailed;
            Log(std::string("FAILED ") + c.name);
        }
    }
    goldenDiffs = CompareGolden(dumpPath);
    Log(std::to_string(testsRun) + " tests, " + std::to_string(testsFailed) + " failed; golden diffs: " +
        std::to_string(goldenDiffs));
    return testsFailed == 0 && goldenDiffs == 0 ? 0 : 1;
}

}  // namespace bjtest

int main(int argc, char** argv)
{
    int run, failed, diffs;
#ifdef __SWITCH__
    (void)argc;
    (void)argv;
    consoleInit(nullptr);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    bjtest::reportFile = std::fopen("sdmc:/bj_runtime_tests.txt", "w");
    std::printf("BJ runtime tests: running...\n");
    consoleUpdate(nullptr);
    int rc = bjtest::RunAll(run, failed, diffs, nullptr);
    if (bjtest::reportFile) std::fclose(bjtest::reportFile);
    std::printf("%d tests, %d failed\ngolden diffs: %d\n\n%s\n\nreport: sdmc:/bj_runtime_tests.txt\npress + to exit\n",
                run, failed, diffs, rc == 0 ? "ALL PASSED" : "FAILURES");
    while (appletMainLoop())
    {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
    return rc;
#else
    const char* dump = nullptr;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--dump") == 0 && i + 1 < argc)
            dump = argv[++i];
        else
            bjtest::reportFile = std::fopen(argv[i], "w");
    }
    int rc = bjtest::RunAll(run, failed, diffs, dump);
    if (bjtest::reportFile) std::fclose(bjtest::reportFile);
    return rc;
#endif
}
