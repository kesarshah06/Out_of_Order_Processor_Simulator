#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <iomanip>
#include "Processor.h"

using namespace std;

struct CaptureStdout {
    ostringstream buf;
    streambuf* old;
    CaptureStdout()  { old = cout.rdbuf(buf.rdbuf()); }
    ~CaptureStdout() { cout.rdbuf(old); }
    string get()     { return buf.str(); }
};

static string trimStr(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return (a == string::npos) ? "" : s.substr(a, b - a + 1);
}

static bool isInteger(const string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-') ? 1 : 0;
    for (; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
    return true;
}

//  Normalise for comparison 
// Strips: BOM, \r, "[+]/[!] Execution" header, blank lines,
// "Branch Predictor Stats", cycle number from STATE header,
//  collapses all memory (pure-int) lines into one canonical line.
static string normalise(const string& raw) {
    istringstream in(raw);
    ostringstream out;
    string line;
    vector<string> memTokens;
    bool inMem = false;

    auto flushMem = [&]() {
        if (memTokens.empty()) return;
        for (size_t i = 0; i < memTokens.size(); i++) {
            if (i) out << " ";
            out << memTokens[i];
        }
        out << "\n";
        memTokens.clear();
        inMem = false;
    };

    while (getline(in, line)) {
        if (line.size() >= 3 &&
            (unsigned char)line[0]==0xEF &&
            (unsigned char)line[1]==0xBB &&
            (unsigned char)line[2]==0xBF) line = line.substr(3);
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (line.find("[+] Execution") != string::npos) continue;
        if (line.find("[!] Execution") != string::npos) continue;
        if (trimStr(line).empty()) continue;
        if (line.find("Branch Predictor Stats") != string::npos) continue;
        if (line.find("=== ARCHITECTURAL STATE") != string::npos) {
            flushMem();
            out << "=== ARCHITECTURAL STATE ===\n";
            continue;
        }

        string t = trimStr(line);
        istringstream ts(t);
        string tok;
        bool allInts = true;
        vector<string> lt;
        while (ts >> tok) {
            if (!isInteger(tok)) { allInts = false; break; }
            lt.push_back(tok);
        }

        if (allInts && !lt.empty()) {
            for (auto& x : lt) memTokens.push_back(x);
            inMem = true;
        } else {
            if (inMem) flushMem();
            out << line << "\n";
        }
    }
    flushMem();

    string s = out.str();
    while (!s.empty() && (s.back()=='\n' || s.back()=='\r')) s.pop_back();
    return s;
}

static string loadFile(const string& path) {
    ifstream f(path);
    if (!f.is_open()) return "";
    ostringstream oss; oss << f.rdbuf();
    return oss.str();
}

//Run simulator, capture full output 
static string simulate(const string& code_path, int max_cycles,
                       bool& out_exc, bool& out_limit) {
    ProcessorConfig config;
    Processor cpu(config);
    cpu.loadProgram(code_path);

    int cycles = 0;
    out_limit  = false;
    while (cpu.step()) {
        if (++cycles >= max_cycles) { out_limit = true; break; }
    }
    out_exc = cpu.exception;

    CaptureStdout cap;
    if (out_limit)
        cout << "\n[!] Execution halted at cycle limit: " << max_cycles << "\n";
    else if (out_exc)
        cout << "\n[+] Execution halted due to exception after "
             << cpu.clock_cycle << " cycles.\n";
    else
        cout << "\n[+] Execution complete naturally in "
             << cpu.clock_cycle << " cycles.\n";
    cpu.dumpArchitecturalState();
    return cap.get();
}

// ─── -gen: write ans files from THIS simulator ────────────────────────────────
static void generateAns(int n, int max_cycles) {
    string code = "programs/code" + to_string(n) + ".txt";
    string ans  = "programs/ans"  + to_string(n) + ".txt";
    cout << "Writing " << ans << " from " << code << " ... "; cout.flush();

    bool exc=false, limit=false;
    string raw;
    try { raw = simulate(code, max_cycles, exc, limit); }
    catch(...) { cout << "ERROR\n"; return; }

    ofstream f(ans);
    if (!f) { cout << "CANNOT WRITE\n"; return; }
    f << raw;
    if (limit)    cout << "done (cycle limit)\n";
    else if (exc) cout << "done (exception after " << "? cycles)\n";
    else          cout << "done\n";
}


static void printBoxed(const string& raw) {
    istringstream ss(raw);
    string line;
    while (getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        cout << "│  " << line << "\n";
    }
}

// run one test
static bool runTest(int n, int max_cycles) {
    string code = "programs/code" + to_string(n) + ".txt";
    string ans  = "programs/ans"  + to_string(n) + ".txt";

    cout << "Test " << n << " ──────────────────────────────────────\n";
    cout << "program : " << code << "\n";
    cout << "expected: " << ans  << "\n│\n";

    bool exc=false, limit=false;
    string raw_got;
    try { raw_got = simulate(code, max_cycles, exc, limit); }
    catch(...) {
        cout << "│  [ERROR] failed to run\n└─ FAIL\n\n";
        return false;
    }

    // print actual output 
    cout << "│  --- ACTUAL OUTPUT ---\n";
    printBoxed(raw_got);
    cout << "│\n";

    string raw_exp = loadFile(ans);
    bool   no_ans  = raw_exp.empty();

    if (no_ans) {
        cout << "(no ans file — run with -gen to create one)\n";
        cout << "FAIL \n\n";
        return false;
    }

    //Print expected output
    cout << "EXPECTED OUTPUT\n";
    printBoxed(raw_exp);
    cout << "------\n";

    string got      = normalise(raw_got);
    string expected = normalise(raw_exp);
    bool   passed   = (got == expected);

    if (passed) {
        cout << "└─ PASS ✓\n\n";
    } else {
        // Show first differing line
        vector<string> gv, ev;
        { istringstream ss(got);      string l; while(getline(ss,l)) gv.push_back(l); }
        { istringstream ss(expected); string l; while(getline(ss,l)) ev.push_back(l); }
        int nm = (int)max(gv.size(), ev.size());
        auto tr = [](const string& s){ return s.size()>110?s.substr(0,107)+"...":s; };
        for (int i = 0; i < nm; i++) {
            string g = i<(int)gv.size() ? gv[i] : "<missing>";
            string e = i<(int)ev.size() ? ev[i] : "<missing>";
            if (g != e) {
                cout << "│  ✗ First mismatch on line " << i+1 << ":\n";
                cout << "│    GOT:      " << tr(g) << "\n";
                cout << "│    EXPECTED: " << tr(e) << "\n";
                break;
            }
        }
        cout << "└─ FAIL ✗\n\n";
    }
    return passed;
}

int main(int argc, char* argv[]) {
    int  max_cycles = 50000;
    int  only_test  = -1;
    bool gen_mode   = false;

    for (int i = 1; i < argc; i++) {
        if (string(argv[i]) == "-cycles" && i+1<argc) max_cycles = stoi(argv[++i]);
        if (string(argv[i]) == "-test"   && i+1<argc) only_test  = stoi(argv[++i]);
        if (string(argv[i]) == "-gen")                gen_mode   = true;
    }

    const int NUM = 5;

    if (gen_mode) {
        cout << "\n[GEN] Writing ans files from this simulator\n\n";
        for (int i = 1; i <= NUM; i++) {
            if (only_test != -1 && i != only_test) continue;
            generateAns(i, max_cycles);
        }
        cout << "\nDone. Run 'make test' to verify.\n\n";
        return 0;
    }

    int passed=0, total=0;

    cout << "Out-of-Order Processor Tests\n";

    for (int i = 1; i <= NUM; i++) {
        if (only_test != -1 && i != only_test) continue;
        total++;
        if (runTest(i, max_cycles)) passed++;
    }

    cout << "----------------------------------------\n";
    cout << "  Results: " << passed << "/" << total << " tests passed";
    if (passed == total) cout << " All correct\n";
    else                 cout <<  (total-passed) << " failing\n";
    cout << "----------------------------------------\n\n";

    return (passed == total) ? 0 : 1;
}