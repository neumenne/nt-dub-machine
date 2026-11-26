// Host-side stand-ins for the firmware functions the plug-in imports (they do not exist on the
// Mac). Include this BEFORE ../Source/Plugin.cpp, in exactly one translation unit per program.
//
// What is modelled, and what is only assumed about the real firmware 1.19.0:
//  * NT_setParameterFromAudio: recorded per instance. When the written value shows up in v[] is
//    not documented, so it is a setting: Instance::delay = 0 writes v[] inside the call (visible
//    to the rest of the same step()), delay = k makes it visible at the start of the k-th
//    following block. The fake neither clamps nor rejects values; out-of-range values, unknown
//    algorithm indices and unknown parameter numbers are counted as faults of the plug-in.
//  * NT_parameterOffset returns 1 (not 0), so a call that forgets the offset hits the wrong
//    parameter and is caught.
//  * NT_algorithmIndex returns the index the test gave the instance, or -1 for an unknown one.
//  * _NT_jsonStream / _NT_jsonParse work on a flat token list (Json). Assumptions, taken from
//    the comments in serialisation.h and the official examples: serialise() starts inside an
//    open object; matchName() consumes the name token only when it matches; skipMember()
//    consumes a name and its whole value; numberOfObjectMembers() / numberOfArrayElements()
//    consume the container token; number(int&) fails on anything but a number.
#pragma once
#define _DISTINGNT_SERIALISATION_INTERNAL // makes the two constructors public (host side)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <distingnt/api.h>
#include <distingnt/serialisation.h>
#include <string>
#include <vector>

namespace fake {
enum { kParameterOffset = 1 };

struct Call {
    long block;         // block during which the plug-in made the call
    uint32_t algorithm; // algorithm index as passed
    int parameter;      // parameter number with the offset removed
    int16_t value;
};
struct Instance {
    const _NT_algorithm *algorithm = nullptr;
    int16_t *v = nullptr;
    const _NT_parameter *table = nullptr;
    int numParameters = 0;
    int32_t index = 5; // what NT_algorithmIndex reports; -1 = "not found"
    int delay = 0;     // blocks until a written value is visible in v[] (0 = inside the call)
    long block = 0;
    std::vector<Call> calls;
    struct Pending {
        long due;
        int parameter;
        int16_t value;
    };
    std::vector<Pending> pending;
    long faults = 0; // calls a correct plug-in never makes
    // Call at the start of every block, before step(): lands the writes that are due.
    void beginBlock() {
        ++block;
        size_t kept = 0;
        for (size_t k = 0; k < pending.size(); ++k) {
            if (pending[k].due <= block)
                v[pending[k].parameter] = pending[k].value;
            else
                pending[kept++] = pending[k];
        }
        pending.resize(kept);
    }
    int callsInBlock(long b) const {
        int n = 0;
        for (size_t k = calls.size(); k-- > 0 && calls[k].block >= b;)
            n += calls[k].block == b;
        return n;
    }
};
static std::vector<Instance *> instances;
static long strayCalls = 0; // parameter writes that hit no registered instance
static void attach(Instance *i) {
    instances.push_back(i);
}
static void detach(Instance *i) {
    for (size_t k = 0; k < instances.size(); ++k)
        if (instances[k] == i) {
            instances.erase(instances.begin() + (long)k);
            return;
        }
}

// What the plug-in drew last, by line (y coordinate).
struct Text {
    int x, y;
    std::string s;
};
static std::vector<Text> drawn;
static std::string lineAt(int y) {
    std::string s;
    for (const Text &t : drawn)
        if (t.y == y && t.x == 4)
            s = t.s;
    return s;
}

// A JSON document as a flat list of tokens, in document order.
struct Token {
    enum Type { kObject, kArray, kName, kInt, kFloat, kString, kBool, kNull };
    Type type;
    int n;         // members / elements, the integer, or the boolean
    float f;
    std::string s; // name or string
};
struct Json {
    std::vector<Token> t;
    std::vector<size_t> open; // stream: indices of the open containers
    long faults = 0;          // stream: malformed output of the plug-in
    long calls = 0;           // parser: calls made (hang detector)
    bool wantName = true;     // stream: inside an object, a name comes next
    Json() {
        start();
    }
    // The host has opened the algorithm's object before it calls serialise().
    void start() {
        t.clear();
        open.clear();
        t.push_back({Token::kObject, 0, 0.f, ""});
        open.push_back(0);
        wantName = true;
        faults = calls = 0;
    }
    void name(const char *s) {
        t.push_back({Token::kName, 0, 0.f, s});
        ++t[0].n;
    }
    void integer(int v) {
        t.push_back({Token::kInt, v, 0.f, ""});
    }
    void array(int n) {
        t.push_back({Token::kArray, n, 0.f, ""});
    }
    void object(int n) {
        t.push_back({Token::kObject, n, 0.f, ""});
    }
    void string(const char *s) {
        t.push_back({Token::kString, 0, 0.f, s});
    }
    // A value is about to be written by the stream: keep the container counts right.
    void value() {
        if (open.empty()) {
            ++faults;
            return;
        }
        Token &c = t[open.back()];
        if (c.type == Token::kObject) {
            if (wantName)
                ++faults; // a value without a member name
            wantName = true;
        } else {
            ++c.n;
        }
    }
};
enum { kParserCallLimit = 50 * 1000 * 1000 };
} // namespace fake

extern "C" {
extern const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};
void NT_drawText(int x, int y, const char *s, int, _NT_textAlignment, _NT_textSize) {
    fake::drawn.push_back({x, y, s ? s : ""});
}
int NT_intToString(char *b, int32_t n) {
    return std::snprintf(b, 24, "%d", n);
}
}
int32_t NT_algorithmIndex(const _NT_algorithm *algorithm) {
    for (fake::Instance *i : fake::instances)
        if (i->algorithm == algorithm)
            return i->index;
    return -1;
}
uint32_t NT_parameterOffset(void) {
    return fake::kParameterOffset;
}
void NT_setParameterFromAudio(uint32_t algorithmIndex, uint32_t parameter, int16_t value) {
    fake::Instance *target = nullptr;
    for (fake::Instance *i : fake::instances)
        if (i->index >= 0 && (uint32_t)i->index == algorithmIndex)
            target = i;
    if (!target) {
        ++fake::strayCalls;
        return;
    }
    int p = (int)parameter - fake::kParameterOffset;
    target->calls.push_back({target->block, algorithmIndex, p, value});
    if (p < 0 || p >= target->numParameters) {
        ++target->faults;
        return;
    }
    if (target->table && (value < target->table[p].min || value > target->table[p].max))
        ++target->faults;
    if (target->delay <= 0)
        target->v[p] = value;
    else
        target->pending.push_back({target->block + target->delay, p, value});
}

// ---- _NT_jsonStream over fake::Json ----------------------------------------------------------
_NT_jsonStream::_NT_jsonStream(void *r) : refCon(r) {}
_NT_jsonStream::~_NT_jsonStream() {}
void _NT_jsonStream::openArray(void) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kArray, 0, 0.f, ""});
    j.open.push_back(j.t.size() - 1);
}
void _NT_jsonStream::closeArray(void) {
    fake::Json &j = *(fake::Json *)refCon;
    if (j.open.size() < 2 || j.t[j.open.back()].type != fake::Token::kArray)
        ++j.faults;
    else
        j.open.pop_back();
}
void _NT_jsonStream::openObject(void) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kObject, 0, 0.f, ""});
    j.open.push_back(j.t.size() - 1);
    j.wantName = true;
}
void _NT_jsonStream::closeObject(void) {
    fake::Json &j = *(fake::Json *)refCon;
    if (j.open.size() < 2 || j.t[j.open.back()].type != fake::Token::kObject || !j.wantName)
        ++j.faults;
    else
        j.open.pop_back();
    j.wantName = true;
}
void _NT_jsonStream::addMemberName(const char *str) {
    fake::Json &j = *(fake::Json *)refCon;
    if (j.open.empty() || j.t[j.open.back()].type != fake::Token::kObject || !j.wantName || !str)
        ++j.faults;
    else
        ++j.t[j.open.back()].n;
    j.t.push_back({fake::Token::kName, 0, 0.f, str ? str : ""});
    j.wantName = false;
}
void _NT_jsonStream::addNumber(int v) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kInt, v, 0.f, ""});
}
void _NT_jsonStream::addNumber(float v) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kFloat, 0, v, ""});
}
void _NT_jsonStream::addString(const char *str) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kString, 0, 0.f, str ? str : ""});
}
void _NT_jsonStream::addFourCC(uint32_t v) {
    char s[5] = {(char)v, (char)(v >> 8), (char)(v >> 16), (char)(v >> 24), 0};
    addString(s);
}
void _NT_jsonStream::addBoolean(bool v) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kBool, v, 0.f, ""});
}
void _NT_jsonStream::addNull(void) {
    fake::Json &j = *(fake::Json *)refCon;
    j.value();
    j.t.push_back({fake::Token::kNull, 0, 0.f, ""});
}

// ---- _NT_jsonParse over fake::Json -----------------------------------------------------------
namespace fake {
static const Token *at(void *refCon, int i) {
    Json &j = *(Json *)refCon;
    if (++j.calls > kParserCallLimit) {
        std::fprintf(stderr, "FAIL (fatal): the plug-in does not stop parsing (hang)\n");
        std::exit(1);
    }
    return (i >= 0 && (size_t)i < j.t.size()) ? &j.t[(size_t)i] : nullptr;
}
// Index behind the value that starts at i, or -1 if the document ends first.
static int skipValue(const Json &j, int i, int depth = 0) {
    if (i < 0 || (size_t)i >= j.t.size() || depth > 64)
        return -1;
    const Token &t = j.t[(size_t)i];
    ++i;
    if (t.type == Token::kName)
        return -1; // a name is not a value
    if (t.type == Token::kArray) {
        for (int k = 0; k < t.n; ++k)
            if ((i = skipValue(j, i, depth + 1)) < 0)
                return -1;
    } else if (t.type == Token::kObject) {
        for (int k = 0; k < t.n; ++k) {
            if ((size_t)i >= j.t.size() || j.t[(size_t)i].type != Token::kName)
                return -1;
            if ((i = skipValue(j, i + 1, depth + 1)) < 0)
                return -1;
        }
    }
    return i;
}
} // namespace fake
_NT_jsonParse::_NT_jsonParse(void *r, int start) : refCon(r), i(start) {}
_NT_jsonParse::~_NT_jsonParse() {}
bool _NT_jsonParse::numberOfArrayElements(int &num) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kArray)
        return false;
    num = t->n;
    ++i;
    return true;
}
bool _NT_jsonParse::numberOfObjectMembers(int &num) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kObject)
        return false;
    num = t->n;
    ++i;
    return true;
}
bool _NT_jsonParse::matchName(const char *name) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kName || t->s != name)
        return false;
    ++i;
    return true;
}
bool _NT_jsonParse::skipMember(void) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kName)
        return false;
    int next = fake::skipValue(*(fake::Json *)refCon, i + 1);
    if (next < 0)
        return false;
    i = next;
    return true;
}
bool _NT_jsonParse::number(int &v) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kInt)
        return false;
    v = t->n;
    ++i;
    return true;
}
bool _NT_jsonParse::number(float &v) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || (t->type != fake::Token::kInt && t->type != fake::Token::kFloat))
        return false;
    v = t->type == fake::Token::kInt ? (float)t->n : t->f;
    ++i;
    return true;
}
bool _NT_jsonParse::string(const char *&str) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kString)
        return false;
    str = t->s.c_str();
    ++i;
    return true;
}
bool _NT_jsonParse::boolean(bool &v) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kBool)
        return false;
    v = t->n != 0;
    ++i;
    return true;
}
bool _NT_jsonParse::null(void) {
    const fake::Token *t = fake::at(refCon, i);
    if (!t || t->type != fake::Token::kNull)
        return false;
    ++i;
    return true;
}
