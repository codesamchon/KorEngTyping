#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <imm.h>
#include <algorithm>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "imm32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")

#define WM_TRAYICON          (WM_USER + 1)
#define WM_APP_CORRECT       (WM_USER + 2)
#define WM_APP_MANUAL_FIX    (WM_USER + 3)

#define ID_TRAY_TOGGLE       1001
#define ID_TRAY_AUTOSW       1002
#define ID_TRAY_IGNORE       1003
#define ID_TRAY_AUTORUN      1004
#define ID_TRAY_EXIT         1005
#define ID_TRAY_AUTO_ON      1006
#define ID_TRAY_AUTO_OFF     1007
#define ID_HK_CTRL_ALT_SP    1011
#define ID_HK_CTRL_SHIFT_SP  1012
#define ID_HK_PAUSE          1013
#define ID_HK_F8             1014

#define HOTKEY_TOGGLE_ID     1
#define HOTKEY_MANUAL_ID     2

#define INJECT_TAG           0x484B4658UL

static HHOOK g_kbHook = nullptr;
static HHOOK g_msHook = nullptr;
static HWND  g_hwnd   = nullptr;
static HICON g_hIconActive = nullptr;
static HICON g_hIconPaused = nullptr;
static NOTIFYICONDATAW g_nid = {};

static bool  g_enabled        = true; // 스페이스 자동 수정 ON/OFF
static bool  g_autoSwitchIme  = true;
static bool  g_korMode        = false;
static bool  g_injecting      = false;
static DWORD g_lastToggleTick = 0;
static int   g_manualHkPreset = 0;    // 0: Ctrl+Alt+Space, 1: Ctrl+Shift+Space, 2: Pause, 3: F8
static volatile LONG g_manualBusy = 0;
static DWORD g_ctrlHangulTick = 0;
static bool  handleHookHotkeys(WPARAM wParam, DWORD vk);

struct KeyStroke {
    char ch;
    bool wasKor;
};

struct PendingCorrection {
    int backspaceCount;
    std::wstring replacement;
    bool fromKorToEng;
    bool spaceBlocked;
};

static std::vector<KeyStroke> g_buffer;
static std::wstring g_trailingPunct;
static bool g_wordPoisoned = false;

static PendingCorrection g_pending;
static std::string g_lastRawCorrected;
static std::vector<std::string> g_sessionIgnored;

// --- 표준 두벌식 자모 테이블 ---
static const wchar_t CHO_TABLE[19] = {
    L'ㄱ',L'ㄲ',L'ㄴ',L'ㄷ',L'ㄸ',L'ㄹ',L'ㅁ',L'ㅂ',L'ㅃ',L'ㅅ',
    L'ㅆ',L'ㅇ',L'ㅈ',L'ㅉ',L'ㅊ',L'ㅋ',L'ㅌ',L'ㅍ',L'ㅎ'
};
static const wchar_t JUNG_TABLE[21] = {
    L'ㅏ',L'ㅐ',L'ㅑ',L'ㅒ',L'ㅓ',L'ㅔ',L'ㅕ',L'ㅖ',L'ㅗ',L'ㅘ',L'ㅙ',
    L'ㅚ',L'ㅛ',L'ㅜ',L'ㅝ',L'ㅞ',L'ㅟ',L'ㅠ',L'ㅡ',L'ㅢ',L'ㅣ'
};
static const wchar_t JONG_TABLE[28] = {
    0,L'ㄱ',L'ㄲ',L'ㄳ',L'ㄴ',L'ㄵ',L'ㄶ',L'ㄷ',L'ㄹ',L'ㄺ',L'ㄻ',L'ㄼ',
    L'ㄽ',L'ㄾ',L'ㄿ',L'ㅀ',L'ㅁ',L'ㅂ',L'ㅄ',L'ㅅ',L'ㅆ',L'ㅇ',L'ㅈ',
    L'ㅊ',L'ㅋ',L'ㅌ',L'ㅍ',L'ㅎ'
};

// --- 힙 메모리를 쓰지 않는 정적 정렬 영단어 사전 (.rdata 상주) ---
static const char* const COMMON_ENG[] = {
    "able", "about", "above", "abs", "absent", "absorb", "abspath", "accept", "access", "account",
    "across", "act", "action", "active", "actual", "add", "address", "admin", "after", "again",
    "against", "age", "agent", "ago", "agree", "aha", "ahead", "ahem", "aid", "aim",
    "air", "airy", "aka", "alarm", "alaska", "album", "alert", "algo", "align", "alive",
    "all", "allow", "almost", "alone", "along", "already", "alright", "also", "alt", "alter",
    "altkey", "always", "am", "amend", "amount", "an", "analysis", "ancient", "and", "angle",
    "animal", "another", "ansi", "answer", "anti", "any", "anybody", "anyone", "anything", "anywhere",
    "app", "appear", "apple", "apply", "apr", "april", "apt", "area", "arg", "args",
    "array", "arrive", "art", "article", "artist", "as", "ask", "asleep", "aspect", "assert",
    "assign", "assist", "assume", "async", "at", "attack", "attempt", "attend", "auctor", "audio",
    "audit", "aug", "augment", "august", "auth", "author", "authority", "auto", "autofit", "autofocus",
    "autumn", "avail", "average", "avoid", "awake", "away", "baby", "back", "bad", "bag",
    "bake", "balance", "ball", "banana", "band", "bank", "bar", "base", "basic", "basket",
    "batch", "bath", "battle", "be", "beach", "bear", "beat", "beauty", "because", "become",
    "bed", "beef", "before", "begin", "behind", "believe", "bell", "belong", "below", "belt",
    "bench", "beside", "best", "beta", "better", "between", "beyond", "bias", "bicycle", "big",
    "bill", "bin", "binary", "bind", "bird", "birth", "bit", "black", "blanket", "blind",
    "block", "blog", "blood", "blow", "blue", "board", "boat", "body", "boil", "bold",
    "bomb", "bone", "book", "bool", "boolean", "boot", "border", "born", "borrow", "boss",
    "both", "bottle", "bottom", "bought", "bound", "box", "boy", "brain", "branch", "brand",
    "brave", "bread", "break", "breakfast", "breath", "bridge", "brief", "bright", "bring", "broad",
    "broken", "brother", "brown", "brush", "bucket", "buffer", "bug", "build", "built", "bulk",
    "bundle", "burn", "bus", "business", "busy", "button", "buy", "by", "byte", "bytes",
    "cab", "cabin", "cache", "cake", "calc", "call", "calm", "camera", "camp", "can",
    "cancel", "candy", "cap", "capital", "capture", "car", "card", "care", "career", "careful",
    "cargo", "carry", "case", "cast", "cat", "catch", "category", "cause", "cbs", "ceiling",
    "cell", "center", "central", "century", "certain", "chain", "chair", "chalk", "chance", "change",
    "channel", "char", "character", "charge", "charmap", "chart", "chase", "chat", "chdir", "cheap",
    "check", "cheese", "chef", "chemical", "chest", "chicken", "chief", "child", "chip", "chk",
    "choice", "choose", "chr", "chrome", "church", "circle", "city", "claim", "clang", "clarify",
    "clarity", "clash", "class", "clause", "clean", "clear", "cli", "click", "client", "climb",
    "clip", "clock", "clone", "close", "cloth", "cloud", "clr", "cls", "clsid", "club",
    "cluster", "cmake", "cmap", "cmd", "cnt", "coach", "coal", "coast", "coat", "cocoa",
    "code", "codec", "codelen", "coffee", "cold", "collect", "color", "column", "comb", "combine",
    "come", "comfort", "command", "comment", "commit", "common", "compact", "company", "compare", "compile",
    "complete", "complex", "compute", "computer", "concat", "concept", "concern", "concert", "conclude", "condition",
    "config", "confirm", "connect", "console", "const", "constant", "context", "continue", "contract", "control",
    "convert", "cook", "cookie", "cool", "copy", "coral", "core", "corn", "corner", "coro",
    "corp", "correct", "cos", "cosh", "cost", "cotton", "couch", "cough", "could", "count",
    "counter", "country", "couple", "course", "court", "cousin", "cover", "cow", "cpan", "cps",
    "cpu", "crack", "crash", "cream", "create", "credit", "crew", "critical", "crop", "cross",
    "crowd", "crown", "crypto", "css", "csv", "ctrl", "cup", "cur", "curl", "currency",
    "current", "cursor", "curtain", "curve", "custom", "cut", "cute", "cyan", "cycle", "dad",
    "daily", "damage", "dance", "danger", "dark", "data", "database", "date", "datetime", "daughter",
    "dawn", "day", "dbf", "dbs", "dead", "deal", "dear", "death", "debug", "dec",
    "december", "decide", "decimal", "declare", "decode", "deep", "deer", "default", "defer", "define",
    "degree", "delay", "delete", "deliver", "demand", "demo", "dense", "dentist", "depend", "deploy",
    "depth", "derive", "desc", "describe", "desert", "design", "desk", "desktop", "destroy", "detail",
    "detect", "dev", "develop", "device", "devil", "dialog", "diam", "diamond", "diary", "dict",
    "did", "didn", "die", "diet", "dif", "diff", "differ", "dig", "digit", "dim",
    "dinner", "dir", "direct", "dirpath", "dirty", "disable", "disc", "disco", "discord", "discuss",
    "dish", "disk", "disney", "disp", "display", "distance", "distinct", "disturb", "ditch", "ditto",
    "div", "divide", "django", "dml", "dns", "do", "doc", "dock", "docker", "docs",
    "doctor", "docu", "document", "dog", "doll", "dollar", "domain", "done", "door", "dos",
    "dot", "double", "doubt", "down", "download", "dozen", "draft", "drag", "drama", "draw",
    "dream", "dress", "drink", "drive", "driver", "drop", "drug", "drum", "dry", "dual",
    "duck", "due", "dull", "dump", "dur", "during", "dust", "dutch", "duty", "dynamic",
    "each", "eager", "ear", "early", "earn", "earth", "ease", "east", "easy", "eat",
    "echo", "edge", "edit", "editor", "effect", "effort", "egg", "eight", "eighth", "either",
    "elder", "elect", "elem", "element", "eleven", "elf", "elif", "els", "else", "email",
    "embed", "emf", "eml", "empty", "emsp", "enable", "encode", "end", "endian", "endif",
    "endwith", "enemy", "energy", "engine", "england", "enjoy", "enough", "ensp", "ent", "enter",
    "entire", "entity", "entry", "enum", "env", "eof", "eol", "eos", "eot", "eps",
    "equal", "equip", "era", "err", "error", "escape", "essay", "essential", "establish", "estimate",
    "euro", "eval", "even", "evening", "event", "ever", "every", "exact", "exam", "example",
    "except", "excite", "exclude", "excuse", "exec", "execute", "exercise", "exist", "exit", "expect",
    "expensive", "explain", "explicit", "export", "expose", "express", "extend", "extra", "eye", "face",
    "fact", "factor", "factory", "fail", "fair", "fall", "false", "family", "famous", "fan",
    "fancy", "far", "farm", "fast", "fat", "father", "fault", "favor", "fear", "feather",
    "feature", "feb", "february", "feed", "feel", "female", "fence", "fetch", "few", "field",
    "fierce", "fifo", "fifteen", "fifth", "fifty", "fight", "figma", "figure", "file", "fill",
    "film", "filter", "final", "finally", "find", "fine", "finger", "finish", "fire", "firm",
    "first", "fish", "fit", "five", "fix", "fixme", "flag", "flake", "flame", "flap",
    "flash", "flask", "flat", "flavor", "flesh", "flex", "flight", "float", "floor", "flour",
    "flow", "flower", "flt", "flto", "flush", "fly", "fmt", "focus", "fold", "folder",
    "follow", "font", "food", "fool", "foot", "football", "for", "force", "foreign", "forest",
    "forever", "forget", "fork", "form", "formal", "format", "forth", "forty", "forward", "found",
    "four", "fourth", "fox", "fps", "frame", "free", "freeze", "french", "fresh", "friday",
    "friend", "frog", "from", "front", "fruit", "fuchsia", "fuel", "full", "fun", "func",
    "function", "funny", "fur", "further", "future", "gain", "gallery", "game", "gap", "garage",
    "garden", "gas", "gate", "gather", "gear", "gen", "general", "generate", "gentle", "gentleman",
    "germ", "gesture", "get", "ghost", "giant", "gid", "gift", "girl", "git", "github",
    "gitlab", "give", "glad", "glass", "global", "glove", "glue", "gmap", "gmt", "go",
    "goal", "goat", "god", "gold", "golden", "good", "goodbye", "goose", "got", "goto",
    "govern", "gpa", "gps", "grace", "grade", "grain", "grand", "grant", "grass", "grave",
    "gray", "great", "green", "greet", "grew", "grey", "grid", "grief", "grill", "grin",
    "grind", "grip", "grocery", "ground", "group", "grow", "growth", "guam", "guard", "guess",
    "guest", "guide", "guild", "guilt", "guitar", "gun", "guru", "guy", "gym", "habit",
    "hack", "hair", "half", "hall", "hammer", "hand", "handle", "handler", "hang", "happen",
    "happy", "hard", "hardly", "harm", "hash", "hat", "hate", "have", "he", "head",
    "header", "health", "hear", "heart", "heat", "heaven", "heavy", "heel", "height", "hello",
    "help", "hence", "her", "here", "hero", "hers", "hex", "hidden", "hide", "high",
    "hill", "him", "himself", "hint", "hip", "hire", "his", "history", "hit", "hobby",
    "hold", "hole", "holiday", "hollow", "home", "honest", "honey", "honor", "hook", "hope",
    "horn", "horse", "hospital", "host", "hot", "hotel", "hour", "house", "hover", "how",
    "however", "html", "http", "https", "hub", "huge", "human", "humor", "hundred", "hungry",
    "hunt", "hurry", "hurt", "husband", "hut", "ice", "icon", "id", "idea", "ideal",
    "idle", "if", "ignore", "ill", "image", "imagine", "impact", "impl", "import", "improve",
    "in", "inch", "include", "income", "increase", "indeed", "index", "indie", "indoor", "industry",
    "infant", "infect", "infer", "info", "inform", "init", "ink", "inline", "inner", "input",
    "insert", "inside", "inspect", "install", "instance", "instead", "insult", "insure", "int", "integer",
    "intent", "interact", "interest", "interface", "internal", "internet", "into", "intro", "invent", "invest",
    "invite", "invoke", "ip", "iron", "is", "island", "issue", "it", "item", "iter",
    "its", "itself", "jacket", "jail", "jam", "jan", "january", "jar", "java", "javascript",
    "jelly", "jet", "jewel", "job", "join", "joint", "joke", "journal", "journey", "joy",
    "js", "json", "judge", "juice", "jul", "july", "jump", "june", "junior", "jury",
    "just", "kakao", "keep", "kernel", "key", "keyboard", "kick", "kid", "kill", "kind",
    "king", "kiss", "kit", "kitchen", "knee", "knife", "knock", "know", "kotlin", "label",
    "labor", "lack", "ladder", "lady", "lag", "lake", "lamb", "lamp", "land", "lane",
    "language", "large", "laser", "last", "late", "later", "latest", "laugh", "launch", "law",
    "lawn", "lawyer", "layer", "layout", "lazy", "lead", "leaf", "league", "lean", "leap",
    "learn", "least", "leather", "leave", "lecture", "led", "left", "leg", "legal", "lemon",
    "lend", "length", "lens", "less", "lesson", "let", "letter", "level", "lexical", "lib",
    "library", "license", "lid", "lie", "life", "lift", "light", "like", "likely", "limit",
    "line", "linear", "link", "lint", "linux", "lion", "lip", "liquid", "list", "listen",
    "literal", "little", "live", "load", "loader", "loan", "local", "locale", "lock", "lodge",
    "log", "logger", "logic", "login", "lonely", "long", "look", "loop", "loose", "lord",
    "lose", "loss", "lot", "loud", "love", "lovely", "low", "lower", "luck", "lucky",
    "luggage", "lunch", "lung", "machine", "macro", "mad", "magazine", "magic", "mail", "main",
    "major", "make", "male", "mall", "malloc", "man", "manage", "manager", "manner", "manual",
    "many", "map", "mar", "march", "margin", "mark", "market", "marry", "mask", "mass",
    "master", "match", "math", "matrix", "matter", "max", "maybe", "mayor", "me", "meal",
    "mean", "meant", "meat", "medal", "media", "medical", "meet", "melon", "member", "memory",
    "men", "mend", "mental", "mention", "menu", "merchant", "mercy", "mere", "merge", "merry",
    "mesh", "mess", "message", "meta", "metal", "method", "metric", "middle", "might", "mild",
    "mile", "milk", "mill", "million", "mind", "mine", "mineral", "mingw", "mini", "minimal",
    "minister", "minor", "minute", "miracle", "mirror", "miss", "mistake", "mix", "mobile", "mock",
    "mode", "model", "modern", "modest", "modify", "module", "mom", "moment", "monday", "money",
    "monkey", "month", "mood", "moon", "moral", "more", "morning", "most", "mother", "motion",
    "motor", "mount", "mountain", "mouse", "mouth", "move", "movie", "much", "mud", "mug",
    "multi", "multiple", "murder", "muscle", "museum", "music", "must", "mutex", "mutual", "my",
    "myself", "mysql", "nail", "name", "namespace", "narrow", "nation", "native", "natural", "nature",
    "nav", "naver", "near", "neat", "neck", "need", "needle", "negative", "neighbor", "neither",
    "nerve", "net", "network", "neutral", "never", "new", "news", "next", "nice", "night",
    "nine", "ninety", "ninth", "no", "noble", "nobody", "node", "noise", "none", "noon",
    "nor", "normal", "north", "nose", "not", "note", "notebook", "nothing", "notice", "notion",
    "nov", "novel", "november", "now", "nuclear", "null", "num", "number", "numeric", "nurse",
    "nut", "oak", "oauth", "obey", "obj", "object", "observe", "obtain", "ocean", "oct",
    "october", "odd", "of", "off", "offer", "office", "often", "oil", "ok", "okay",
    "old", "olive", "omit", "on", "once", "one", "onion", "online", "only", "onto",
    "open", "opera", "operate", "opinion", "opt", "option", "or", "orange", "orbit", "order",
    "ordinary", "organ", "origin", "os", "other", "ought", "our", "ours", "out", "outdoor",
    "outer", "outline", "output", "outside", "oven", "over", "overall", "overflow", "overlap", "override",
    "owe", "own", "owner", "pace", "pack", "package", "packet", "pad", "page", "pain",
    "paint", "pair", "palace", "pale", "pan", "panel", "panic", "pants", "paper", "para",
    "parade", "parallel", "param", "pardon", "parent", "park", "parse", "parser", "part", "partial",
    "partner", "party", "pass", "password", "past", "paste", "pat", "patch", "path", "patient",
    "pattern", "pause", "pay", "payload", "peace", "peach", "peak", "pear", "pearl", "pen",
    "pencil", "pending", "people", "pepper", "per", "percent", "perfect", "perform", "perhaps", "period",
    "perm", "permit", "person", "pet", "phase", "phone", "photo", "piano", "pick", "picture",
    "piece", "pig", "pile", "pill", "pilot", "pin", "pine", "pink", "pip", "pipe",
    "pitch", "pixel", "pizza", "place", "plain", "plan", "plane", "planet", "plant", "plastic",
    "plate", "platform", "play", "player", "pleasant", "please", "pleasure", "plenty", "plot", "plug",
    "plugin", "plus", "pocket", "pod", "poem", "poet", "point", "pointer", "poison", "police",
    "policy", "polish", "polite", "political", "poll", "pond", "pool", "poor", "pop", "popular",
    "population", "pork", "port", "portal", "pose", "position", "positive", "possess", "possible", "post",
    "pot", "potato", "pour", "powder", "power", "practice", "praise", "pray", "preach", "precious",
    "predict", "prefer", "prefix", "prepare", "present", "preserve", "preset", "president", "press", "pretty",
    "prev", "prevent", "price", "pride", "priest", "primary", "prime", "prince", "princess", "print",
    "prior", "prison", "private", "prize", "pro", "problem", "proceed", "process", "produce", "product",
    "profile", "profit", "program", "project", "promise", "promote", "prompt", "proof", "proper", "property",
    "props", "protect", "proto", "proud", "prove", "provide", "proxy", "pub", "public", "publish",
    "pull", "pulse", "pump", "punch", "punish", "pupil", "puppy", "purchase", "pure", "purple",
    "purpose", "push", "put", "puzzle", "py", "python", "qual", "quality", "quantify", "quantity",
    "quarter", "queen", "query", "question", "queue", "quick", "quiet", "quit", "quite", "quiz",
    "quota", "quote", "rabbit", "race", "radio", "radius", "rail", "rain", "raise", "rake",
    "ram", "random", "range", "rank", "rapid", "rare", "rat", "rate", "rather", "raw",
    "ray", "reach", "react", "read", "reader", "ready", "real", "really", "reason", "receive",
    "recent", "record", "recover", "rect", "red", "reduce", "ref", "refer", "reflect", "refresh",
    "refuse", "reg", "regard", "regex", "region", "register", "regret", "regular", "reject", "relate",
    "relax", "release", "relief", "religion", "reload", "rely", "remain", "remark", "remember", "remind",
    "remote", "remove", "render", "rent", "repair", "repeat", "replace", "reply", "repo", "report",
    "represent", "request", "require", "rescue", "research", "reserve", "reset", "resist", "resolve", "resource",
    "respect", "respond", "response", "rest", "restaurant", "restore", "result", "resume", "retail", "retain",
    "retire", "return", "reveal", "revenge", "reverse", "review", "reward", "rgb", "rhs", "rich",
    "rid", "ride", "rifle", "right", "ring", "ripe", "rise", "risk", "rit", "river",
    "rle", "rmd", "rmdir", "rms", "road", "roar", "roast", "rob", "robot", "rock",
    "rocket", "rod", "role", "roll", "roof", "room", "root", "rope", "ros", "rose",
    "rot", "rough", "round", "route", "router", "row", "royal", "rpc", "rub", "rubber",
    "rude", "rug", "ruin", "rule", "rumor", "run", "rush", "russia", "russian", "rust",
    "sad", "safari", "safe", "sail", "salad", "salary", "sale", "salt", "same", "sample",
    "sand", "sandbox", "sandwich", "sat", "saturday", "sauce", "save", "saw", "say", "scale",
    "scan", "scare", "scene", "schedule", "schema", "school", "science", "scold", "scoop", "scope",
    "score", "scratch", "scream", "screen", "screw", "script", "scroll", "sdk", "sea", "seal",
    "search", "season", "seat", "sec", "second", "secret", "section", "sector", "secure", "see",
    "seed", "seek", "seem", "seen", "seldom", "select", "self", "sell", "sem", "send",
    "senior", "sense", "sentence", "sep", "separate", "september", "seq", "series", "serious", "servant",
    "serve", "server", "service", "session", "set", "setting", "settle", "setup", "seven", "seventeen",
    "seventh", "seventy", "several", "severe", "sew", "sha", "shade", "shadow", "shady", "shake",
    "shall", "shallow", "shame", "shape", "share", "sharp", "sharpen", "she", "shebang", "sheep",
    "sheet", "shelf", "shell", "shelter", "shield", "shift", "shine", "ship", "shirt", "shock",
    "shoe", "shoot", "shop", "shore", "short", "shortcut", "should", "shoulder", "shout", "show",
    "shower", "shr", "shut", "shy", "sick", "sid", "side", "sigh", "sight", "sigma",
    "sign", "signal", "silent", "silk", "silly", "silver", "similar", "simple", "since", "sing",
    "single", "sink", "sir", "sister", "sit", "site", "six", "sixteen", "sixth", "sixty",
    "size", "skate", "skill", "skin", "skip", "skirt", "sky", "slack", "slam", "slant",
    "slap", "slash", "slave", "sld", "sleep", "slice", "slide", "slight", "slim", "slip",
    "slope", "slot", "slow", "small", "smart", "smell", "smile", "smoke", "smooth", "sms",
    "smtp", "snake", "snap", "snd", "sneak", "snow", "so", "soak", "soap", "soccer",
    "social", "society", "sock", "socket", "soda", "sofa", "soft", "soil", "solar", "soldier",
    "solid", "solve", "some", "somebody", "someone", "something", "sometimes", "somewhat", "somewhere", "son",
    "song", "soon", "sore", "sorrow", "sorry", "sort", "sortkey", "sos", "soul", "sound",
    "soup", "sour", "source", "south", "spa", "space", "spam", "span", "spare", "spark",
    "spatial", "spawn", "speak", "spec", "special", "speech", "speed", "spell", "spend", "spent",
    "sphere", "spice", "spider", "spill", "spin", "spirit", "spit", "spite", "splash", "split",
    "spoil", "spoke", "spoon", "sport", "spot", "spread", "spring", "sql", "square", "src",
    "stable", "stack", "staff", "stage", "stain", "stair", "stamp", "stand", "standard", "star",
    "stare", "start", "state", "static", "station", "status", "stay", "steady", "steal", "steam",
    "steel", "steep", "steer", "stem", "step", "stick", "stiff", "still", "sting", "stir",
    "stock", "stomach", "stone", "stood", "stool", "stop", "storage", "store", "storm", "story",
    "stove", "str", "straight", "strain", "strange", "stranger", "straw", "stream", "street", "strength",
    "stretch", "strict", "strike", "string", "strip", "stroke", "strong", "struct", "structure", "struggle",
    "stub", "student", "studio", "study", "stuff", "stupid", "style", "sub", "subject", "submit",
    "substance", "succeed", "success", "such", "suck", "sudan", "sudden", "suffer", "sugar", "suggest",
    "suit", "suite", "sum", "summary", "summer", "sun", "sunday", "super", "supper", "supply",
    "support", "suppose", "sure", "surface", "surprise", "surround", "survive", "suspect", "suspend", "swallow",
    "swap", "swear", "sweat", "sweep", "sweet", "swim", "swing", "switch", "sword", "symbol",
    "sync", "syntax", "sys", "system", "tab", "table", "tag", "tail", "take", "tale",
    "talk", "tall", "tame", "tank", "tap", "tape", "target", "task", "taste", "tax",
    "tbd", "tcp", "tea", "teach", "teacher", "team", "tear", "tech", "technical", "teeth",
    "tel", "telephone", "television", "tell", "temp", "temper", "template", "ten", "tend", "tent",
    "term", "terminal", "terrible", "test", "text", "thai", "than", "thank", "that", "the",
    "their", "them", "theme", "themselves", "then", "theorem", "theory", "there", "therefore", "these",
    "they", "thick", "thin", "thing", "think", "third", "thirteen", "thirty", "this", "tho",
    "thorn", "those", "though", "thought", "thousand", "thread", "threat", "three", "throat", "throttle",
    "through", "throw", "thrown", "thru", "thumb", "thunder", "thursday", "thus", "tick", "ticket",
    "tid", "tide", "tidy", "tie", "tif", "tiger", "tight", "tighten", "till", "time",
    "timer", "tiny", "tip", "tire", "title", "tmp", "to", "toast", "today", "todo",
    "todos", "toe", "together", "toilet", "token", "tomorrow", "ton", "tone", "tongue", "tonight",
    "too", "tool", "toolbar", "tooltip", "top", "topic", "torch", "torn", "tornado", "tos",
    "total", "totp", "touch", "tough", "tour", "toward", "towel", "tower", "town", "toy",
    "trace", "track", "trade", "traffic", "tragedy", "train", "trait", "trans", "trap", "travel",
    "tray", "treasure", "treat", "tree", "trial", "tribe", "trick", "trigger", "trip", "troop",
    "trouble", "truck", "true", "truly", "trunk", "trust", "truth", "try", "ts", "tube",
    "tuesday", "tumble", "tune", "tunnel", "tuple", "turkey", "turn", "turtle", "tutor", "tutorial",
    "twelve", "twenty", "twice", "twin", "twist", "two", "type", "typical", "ubuntu", "ugly",
    "ui", "uint", "ultra", "umbrella", "unable", "uncle", "under", "undo", "unicode", "union",
    "unique", "unit", "unite", "unity", "universe", "unix", "unless", "until", "unusual", "up",
    "update", "upon", "upper", "upset", "urban", "urge", "uri", "url", "us", "usage",
    "use", "useful", "user", "usual", "utf", "util", "uuid", "val", "valid", "valley",
    "valuable", "value", "van", "var", "variety", "various", "vase", "vast", "vba", "vbs",
    "vec", "vector", "vegetable", "vehicle", "ver", "verify", "version", "very", "vessel", "vest",
    "via", "victim", "victory", "video", "view", "village", "vim", "violin", "viridis", "virtual",
    "virus", "visit", "visitor", "visual", "vital", "vivo", "vms", "voice", "void", "vol",
    "volume", "vote", "vowel", "voyage", "vs", "vscode", "vue", "wage", "waist", "wait",
    "wake", "walk", "wall", "wallet", "wander", "want", "war", "warm", "warn", "wash",
    "waste", "watch", "water", "wave", "wax", "way", "we", "weak", "wealth", "weapon",
    "wear", "weather", "weave", "web", "webhook", "webpack", "website", "wedding", "wednesday", "week",
    "weigh", "weight", "welcome", "well", "went", "were", "west", "wet", "whale", "what",
    "whatever", "whatis", "wheat", "wheel", "when", "whenever", "where", "wherever", "whether", "which",
    "while", "whip", "whisper", "whistle", "white", "whl", "who", "whole", "whom", "whose",
    "why", "wid", "wide", "widen", "widow", "width", "wife", "wifi", "wild", "will",
    "win", "wind", "window", "windows", "wine", "wing", "winner", "winter", "wipe", "wire",
    "wise", "wish", "wit", "witch", "with", "within", "without", "witness", "wizard", "wma",
    "wmf", "wnd", "wolf", "woman", "wonder", "wood", "wool", "word", "work", "worker",
    "world", "worm", "worry", "worse", "worship", "worst", "worth", "would", "wound", "wrap",
    "wrapper", "wreck", "wrist", "write", "writer", "wrong", "xls", "xml", "xor", "xpath",
    "yaml", "yard", "yeah", "year", "yellow", "yes", "yesterday", "yet", "yield", "young",
    "youth", "zero", "zip", "zone", "zoo"
};
static const size_t COMMON_ENG_COUNT = sizeof(COMMON_ENG) / sizeof(COMMON_ENG[0]);

static void resetWordState() {
    g_buffer.clear();
    g_trailingPunct.clear();
    g_wordPoisoned = false;
}

static wchar_t keyToJamo(char c) {
    switch (c) {
        case 'r': return L'ㄱ'; case 'R': return L'ㄲ'; case 's': return L'ㄴ';
        case 'e': return L'ㄷ'; case 'E': return L'ㄸ'; case 'f': return L'ㄹ';
        case 'a': return L'ㅁ'; case 'q': return L'ㅂ'; case 'Q': return L'ㅃ';
        case 't': return L'ㅅ'; case 'T': return L'ㅆ'; case 'd': return L'ㅇ';
        case 'w': return L'ㅈ'; case 'W': return L'ㅉ'; case 'c': return L'ㅊ';
        case 'z': return L'ㅋ'; case 'x': return L'ㅌ'; case 'v': return L'ㅍ';
        case 'g': return L'ㅎ';
        case 'k': return L'ㅏ'; case 'o': return L'ㅐ'; case 'i': return L'ㅑ';
        case 'O': return L'ㅒ'; case 'j': return L'ㅓ'; case 'p': return L'ㅔ';
        case 'u': return L'ㅕ'; case 'P': return L'ㅖ'; case 'h': return L'ㅗ';
        case 'y': return L'ㅛ'; case 'n': return L'ㅜ'; case 'b': return L'ㅠ';
        case 'm': return L'ㅡ'; case 'l': return L'ㅣ';
        default:
            if (c >= 'A' && c <= 'Z') return keyToJamo((char)(c - 'A' + 'a'));
            return 0;
    }
}

static int findCho(wchar_t j) {
    for (int i = 0; i < 19; ++i) if (CHO_TABLE[i] == j) return i;
    return -1;
}
static int findJung(wchar_t j) {
    for (int i = 0; i < 21; ++i) if (JUNG_TABLE[i] == j) return i;
    return -1;
}
static int findJong(wchar_t j) {
    for (int i = 1; i < 28; ++i) if (JONG_TABLE[i] == j) return i;
    return -1;
}

static wchar_t combineVowel(wchar_t v1, wchar_t v2) {
    if (v1 == L'ㅗ') {
        if (v2 == L'ㅏ') return L'ㅘ';
        if (v2 == L'ㅐ') return L'ㅙ';
        if (v2 == L'ㅣ') return L'ㅚ';
    } else if (v1 == L'ㅜ') {
        if (v2 == L'ㅓ') return L'ㅝ';
        if (v2 == L'ㅔ') return L'ㅞ';
        if (v2 == L'ㅣ') return L'ㅟ';
    } else if (v1 == L'ㅡ' && v2 == L'ㅣ') return L'ㅢ';
    return 0;
}

static wchar_t combineJong(wchar_t c1, wchar_t c2) {
    if (c1 == L'ㄱ' && c2 == L'ㅅ') return L'ㄳ';
    if (c1 == L'ㄴ') { if (c2 == L'ㅈ') return L'ㄵ'; if (c2 == L'ㅎ') return L'ㄶ'; }
    if (c1 == L'ㄹ') {
        if (c2 == L'ㄱ') return L'ㄺ'; if (c2 == L'ㅁ') return L'ㄻ';
        if (c2 == L'ㅂ') return L'ㄼ'; if (c2 == L'ㅅ') return L'ㄽ';
        if (c2 == L'ㅌ') return L'ㄾ'; if (c2 == L'ㅍ') return L'ㄿ';
        if (c2 == L'ㅎ') return L'ㅀ';
    }
    if (c1 == L'ㅂ' && c2 == L'ㅅ') return L'ㅄ';
    return 0;
}

static bool splitJong(wchar_t jong, wchar_t& first, wchar_t& second) {
    switch (jong) {
        case L'ㄳ': first = L'ㄱ'; second = L'ㅅ'; return true;
        case L'ㄵ': first = L'ㄴ'; second = L'ㅈ'; return true;
        case L'ㄶ': first = L'ㄴ'; second = L'ㅎ'; return true;
        case L'ㄺ': first = L'ㄹ'; second = L'ㄱ'; return true;
        case L'ㄻ': first = L'ㄹ'; second = L'ㅁ'; return true;
        case L'ㄼ': first = L'ㄹ'; second = L'ㅂ'; return true;
        case L'ㄽ': first = L'ㄹ'; second = L'ㅅ'; return true;
        case L'ㄾ': first = L'ㄹ'; second = L'ㅌ'; return true;
        case L'ㄿ': first = L'ㄹ'; second = L'ㅍ'; return true;
        case L'ㅀ': first = L'ㄹ'; second = L'ㅎ'; return true;
        case L'ㅄ': first = L'ㅂ'; second = L'ㅅ'; return true;
        default: return false;
    }
}

// 영문 키 시퀀스 -> 두벌식 한글 조합 (낱자 자모 발생 여부 함께 반환)
static std::wstring engToKor(const std::string& eng, bool& hasIsolatedJamo) {
    hasIsolatedJamo = false;
    std::wstring out;
    out.reserve(eng.size());
    int cho = -1, jung = -1, jong = 0;

    auto flush = [&]() {
        if (cho >= 0 && jung >= 0) {
            out.push_back((wchar_t)(0xAC00 + (cho * 21 + jung) * 28 + jong));
        } else if (cho >= 0) {
            out.push_back(CHO_TABLE[cho]);
            hasIsolatedJamo = true;
        } else if (jung >= 0) {
            out.push_back(JUNG_TABLE[jung]);
            hasIsolatedJamo = true;
        }
        cho = -1; jung = -1; jong = 0;
    };

    for (char c : eng) {
        wchar_t j = keyToJamo(c);
        if (!j) { flush(); out.push_back((wchar_t)c); continue; }

        if (findCho(j) >= 0) {
            if (cho < 0) {
                if (jung >= 0) flush();
                cho = findCho(j);
            } else if (jung < 0) {
                flush();
                cho = findCho(j);
            } else if (jong == 0) {
                int nj = findJong(j);
                if (nj > 0) jong = nj;
                else { flush(); cho = findCho(j); }
            } else {
                wchar_t comb = combineJong(JONG_TABLE[jong], j);
                if (comb) jong = findJong(comb);
                else { flush(); cho = findCho(j); }
            }
        } else if (findJung(j) >= 0) {
            if (jung < 0) {
                jung = findJung(j);
            } else if (jong == 0) {
                wchar_t comb = combineVowel(JUNG_TABLE[jung], j);
                if (comb) jung = findJung(comb);
                else { flush(); jung = findJung(j); }
            } else {
                wchar_t f = 0, s = 0;
                wchar_t curJong = JONG_TABLE[jong];
                if (splitJong(curJong, f, s)) {
                    jong = findJong(f);
                    flush();
                    cho = findCho(s);
                    jung = findJung(j);
                } else {
                    jong = 0;
                    flush();
                    cho = findCho(curJong);
                    jung = findJung(j);
                }
            }
        }
    }
    flush();
    return out;
}

static std::string toLowerAscii(const std::string& s) {
    std::string r = s;
    for (char& c : r) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return r;
}

static bool inEngDict(const std::string& word) {
    auto it = std::lower_bound(
        COMMON_ENG, COMMON_ENG + COMMON_ENG_COUNT, word,
        [](const char* a, const std::string& b) { return std::strcmp(a, b.c_str()) < 0; }
    );
    return (it != COMMON_ENG + COMMON_ENG_COUNT) && (std::strcmp(*it, word.c_str()) == 0);
}

static bool isKnownEnglish(const std::string& raw) {
    std::string low = toLowerAscii(raw);
    if (inEngDict(low)) return true;
    size_t n = low.size();
    // 기본 영어 굴절형 (-s, -es, -ed, -ing, -ly) 보호
    if (n > 3 && low[n - 1] == 's' && inEngDict(low.substr(0, n - 1))) return true;
    if (n > 4 && low.compare(n - 2, 2, "es") == 0 && inEngDict(low.substr(0, n - 2))) return true;
    if (n > 4 && low.compare(n - 2, 2, "ed") == 0 &&
        (inEngDict(low.substr(0, n - 2)) || inEngDict(low.substr(0, n - 1)))) return true;
    if (n > 4 && low.compare(n - 2, 2, "ly") == 0 && inEngDict(low.substr(0, n - 2))) return true;
    if (n > 5 && low.compare(n - 3, 3, "ing") == 0 &&
        (inEngDict(low.substr(0, n - 3)) || inEngDict(low.substr(0, n - 3) + "e"))) return true;
    return false;
}

// 영문 키 모드 전용 약어·명령어·확장자 보호 테이블 (.rdata 상주, 이진 탐색)
static const char* const COMMON_ENG_ABBR[] = {
    "aac", "abs", "ack", "acl", "adc", "admin", 
    "ajax", "aka", "algo", "alsa", "alt", "alu", "amd",
    "ami", "amp", "ansi", "aot", "api", "apk", "apm", "app", "apt", "arg",
    "args", "arm", "arp", "arr", "asap", "ascii", "asic", "asm", "asp", "ast",
    "async", "ata", "atm", "atx", "auth", "aux", "avi", "avx", "awk", "aws",
    "bash", "bat", "bcc", "bgp", "bin", "bios", "blas", "ble", "bmp", "bot",
    "bpm", "bps", "brew", "bsd", "btn", "btw", "cad", "cam", "can", "cap",
    "cargo", "cbc", "cctv", "cdn", "ceo", "cert", "cfg", "cfo", "cgi", "chap",
    "chmod", "chown", "cicd", "cidr", "cifs", "cio", "ciso", "clang", "cli", "clob",
    "cls", "cmake", "cmd", "cmo", "cmos", "cms", "cnc", "cnn", "cnt", "coa",
    "codec", "col", "com", "conf", "config", "conn", "const", "coo", "corba", "cors",
    "cpa", "cpi", "cpm", "cpp", "cpu", "crc", "crd", "crl", "crm", "cron",
    "crt", "crud", "csh", "csp", "csrf", "css", "csv", "cta", "ctf", "cto",
    "ctrl", "ctx", "cuda", "cups", "curl", "cve", "cvs", "cwe", "cxx", "dac",
    "dag", "dao", "dat", "dba", "dbms", "dbus", "dcom", "ddns", "ddos", "ddr",
    "deb", "dec", "def", "del", "deno", "dep", "deps", "des", "dev", "devops",
    "dfs", "dhcp", "diff", "dig", "dim", "dir", "dist", "div", "diy", "dkim",
    "dll", "dlna", "dlp", "dma", "dmarc", "dmesg", "dmg", "dmi", "dml", "dmz",
    "dna", "dnf", "dnn", "dns", "doc", "docs", "docx", "dom", "dos", "dpi",
    "dpk", "dpkg", "dram", "drm", "drv", "dsa", "dsl", "dsm", "dsp", "dst",
    "dtd", "dto", "dtp", "dts", "dup", "dvd", "dvi", "dvr", "dwg", "dxf",
    "eap", "ebpf", "ecc", "ecdh", "ecdsa", "ecs", "eda", "edid", "edr", "edu",
    "efi", "efs", "egp", "ehlo", "eigrp", "ejs", "eks", "elb", "elf", "elk",
    "emacs", "emi", "emmc", "emp", "ems", "enc", "enum", "env", "eof", "eol",
    "eos", "eot", "eps", "epub", "erb", "erd", "erp", "err", "esc", "esd",
    "esg", "esim", "esm", "esp", "eta", "etc", "etf", "eth", "etl", "eval",
    "exe", "exec", "exfat", "exif", "exp", "ext", "faq", "fat", "fcm", "fda",
    "fdd", "fdisk", "feh", "ffmpeg", "fft", "fhd", "fifo", "fig", "flac", "flv",
    "fmt", "fnm", "fomo", "fov", "fpga", "fps", "fpu", "fqdn", "fsck", "fsm",
    "fstab", "ftp", "ftps", "fts", "func", "fyi", "gan", "gcc", "gce", "gcm",
    "gcp", "gdb", "gdi", "gdp", "gdpr", "gem", "geo", "ghc", "ghz", "gif",
    "gimp", "gis", "git", "gke", "glb", "glibc", "glm", "glsl", "gltf", "gmp",
    "gmt", "gnu", "gpg", "gpio", "gpl", "gpo", "gps", "gpt", "gpu", "grep",
    "grpc", "grub", "gsm", "gtk", "gui", "guid", "gvim", "gzip", "hal", "hbase",
    "hdd", "hdfs", "hdmi", "hdr", "heic", "heif", "hevc", "hex", "hid", "hls",
    "hmac", "hpa", "hpc", "hrm", "hsm", "html", "htop", "http", "https", "hud",
    "hwp", "hwpx", "hyperv", "iaas", "iam", "iana", "iban", "ibm", "ican", "icann",
    "icc", "icmp", "ico", "ics", "ict", "ide", "idl", "ids", "idx", "ieee",
    "ietf", "igmp", "iis", "ike", "imap", "ime", "imf", "img", "imho", "imo",
    "inc", "info", "ini", "int", "ioc", "iops", "ios", "iot", "ipa", "ipc",
    "ipo", "ipsec", "iptv", "ipv", "irc", "irda", "irq", "isa", "iscsi", "isdn",
    "iso", "isp", "isr", "issn", "jar", "jaxb", "jdbc", "jdk", "jest", "jit",
    "jms", "jmx", "jni", "jpeg", "jpg", "jre", "json", "jsonp", "jsp", "jstl",
    "jsx", "jtag", "jwt", "kbs", "kdc", "kde", "kext", "khz", "kill", "kms",
    "kpi", "krb", "ksh", "kvm", "lan", "lapack", "lcd", "ldap", "ldd", "ldif",
    "led", "len", "less", "lgtm", "lib", "libc", "lilo", "lint", "lisp", "lldb",
    "llm", "lms", "log", "lol", "lora", "lpd", "lpr", "lru", "lsb", "lsof",
    "lsp", "lstm", "lte", "lto", "lts", "lua", "luks", "lun", "lvm", "lzma",
    "mac", "man", "mapi", "mar", "max", "mbr", "mbti", "mcmc", "mcp", "mcu",
    "mda", "mdm", "mdns", "mfa", "mfc", "mhz", "midi", "mime", "min", "mingw",
    "mips", "mkdir", "mkv", "mlir", "mmap", "mmc", "mmo", "mmorpg", "mms", "mnt",
    "mod", "motd", "mou", "mov", "mpaa", "mpeg", "mpg", "mpi", "mpls", "mqtt",
    "mri", "mru", "msb", "msg", "msi", "msix", "msp", "mssql", "msvc", "mta",
    "mtu", "mua", "mux", "mvc", "mvp", "mvvm", "mxnet", "nac", "nand", "nano",
    "nas", "nasm", "nat", "nav", "ncat", "nda", "ndis", "ndk", "net", "netbios",
    "nfc", "nfs", "nginx", "nic", "nis", "nlp", "nmap", "nmea", "nntp", "node",
    "nohup", "nosql", "npm", "npx", "nslookup", "ntfs", "ntlm", "ntp", "num", "numa",
    "numpy", "nuxt", "nvda", "nvim", "nvme", "nvr", "nvram", "oauth", "obj", "objc",
    "ocr", "odbc", "ode", "odf", "odm", "ods", "odt", "oem", "ofdm", "ogg",
    "oidc", "okr", "olap", "oled", "oltp", "omg", "onnx", "oom", "oop", "opencl",
    "opengl", "openmp", "openssl", "ops", "opt", "orb", "orm", "osd", "osi", "ospf",
    "oss", "ota", "otf", "otp", "ott", "oui", "ova", "ovf", "owasp", "paas",
    "pac", "pam", "pap", "pat", "pbr", "pbx", "pca", "pcb", "pci", "pcie",
    "pcm", "pcre", "pda", "pdf", "pdu", "peap", "pem", "pep", "per", "perl",
    "pgp", "php", "pic", "pid", "pim", "pin", "ping", "pip", "pipx", "pkg",
    "pki", "plc", "plsql", "pmic", "pmo", "pmp", "png", "pnp", "poc", "pod",
    "poe", "pojo", "pop", "pos", "posix", "post", "ppi", "ppid", "ppm", "ppp",
    "pppoe", "ppt", "pptx", "prng", "proc", "prod", "prom", "proto", "psd", "psk",
    "psql", "pst", "pstn", "ptp", "ptr", "pty", "pvc", "pwa", "pwd", "pwm",
    "pxe", "pypi", "pyqt", "qemu", "qhd", "qled", "qml", "qna", "qos", "qps",
    "qspi", "quic", "rad", "rag", "raid", "ram", "rar", "ras", "raw", "rbac",
    "rcp", "rcs", "rdb", "rdbms", "rdf", "rdma", "rdp", "rds", "rect", "redis",
    "ref", "reg", "regex", "rel", "rem", "rep", "repl", "repo", "req", "res",
    "rest", "ret", "rev", "rfc", "rfid", "rgb", "rgba", "rhel", "rip", "risc",
    "rma", "rmd", "rmdir", "rmi", "rms", "rng", "rnn", "roe", "roi", "rom",
    "ros", "row", "rpc", "rpg", "rpm", "rps", "rrp", "rsa", "rss", "rssi",
    "rst", "rsync", "rtc", "rtf", "rtk", "rtl", "rtm", "rtmp", "rtos", "rtp",
    "rts", "rtsp", "rtti", "rtx", "rustc", "saas", "sal", "saml", "san", "sap",
    "sas", "sass", "sata", "sbert", "sbin", "sbs", "scada", "scala", "scm", "scp",
    "scsi", "scss", "sctp", "sda", "sdb", "sdc", "sdd", "sdk", "sdl", "sdlc",
    "sdn", "sdp", "sdr", "sdram", "sdwan", "sec", "sed", "selinux", "seo", "seq",
    "sfc", "sfp", "sftp", "sgml", "sha", "shd", "shm", "siem", "sig", "sim",
    "simd", "sip", "siri", "sku", "sla", "slc", "sli", "slm", "slo", "slt",
    "smb", "smbios", "smd", "smf", "smi", "smime", "smps", "sms", "smtp", "smtps",
    "sna", "sni", "snmp", "sns", "soa", "soap", "soc", "soho", "sol", "sonet",
    "sop", "sos", "sox", "spa", "sparc", "spdx", "spec", "spf", "spi", "spn",
    "sql", "sqlite", "sqs", "sram", "src", "sre", "srgb", "sriov", "srv", "ssd",
    "sse", "ssg", "ssh", "sshd", "ssi", "ssid", "ssl", "sso", "ssr", "ssrf",
    "sst", "stat", "std", "stderr", "stdin", "stdio", "stdlib", "stdout", "stl", "stp",
    "str", "stt", "stun", "sub", "sudo", "suid", "svg", "svm", "svn", "svr",
    "swf", "swig", "swp", "sync", "sys", "syscall", "sysctl", "syslog", "systemd", "tacacs",
    "tar", "tba", "tbd", "tbh", "tcl", "tcp", "tdd", "tdm", "tdma", "tdp",
    "temp", "tex", "tftp", "tgz", "thd", "tif", "tiff", "til", "tldr", "tls",
    "tlv", "tmp", "tmux", "tnt", "toc", "todo", "toml", "tos", "totp", "tpm",
    "tps", "trpc", "tsv", "tsx", "ttf", "ttl", "tts", "tty", "tui", "twrp",
    "txt", "uac", "uart", "uboot", "udp", "uefi", "ufs", "uhd", "uid", "uikit",
    "ulid", "uma", "uml", "unix", "upnp", "ups", "uri", "url", "urn", "usb",
    "usbc", "usr", "utc", "utf", "utp", "uuid", "uwb", "uwp", "vae", "val",
    "var", "vat", "vba", "vbo", "vbs", "vcpu", "vcs", "vdi", "vdom", "vec",
    "venv", "ver", "vesa", "vfs", "vga", "vhd", "vhdl", "vhdx", "vim", "vip",
    "vite", "vlan", "vlc", "vliw", "vlm", "vlsi", "vmdk", "vms", "vmx", "vnc",
    "vnet", "vod", "voip", "vol", "vpc", "vpn", "vps", "vpu", "vram", "vrf",
    "vrm", "vrr", "vrrp", "vsan", "vscode", "vsftpd", "vsix", "vss", "vst", "vtable",
    "vue", "vulkan", "vxlan", "waf", "wan", "war", "wasm", "wav", "wcf", "wdm",
    "web", "webgl", "webm", "webp", "webrtc", "websocket", "wep", "wget", "whl", "who",
    "whoami", "wifi", "wiki", "wim", "win", "winapi", "winget", "wip", "wlan", "wma",
    "wmf", "wmi", "wms", "wmv", "wol", "wpa", "wpad", "wpf", "wps", "wrt",
    "wsdl", "wsgi", "wsl", "wtf", "www", "xaa", "xaml", "xargs", "xauth", "xcb",
    "xcode", "xdg", "xdp", "xen", "xfs", "xhtml", "xinput", "xls", "xlsm", "xlsx",
    "xml", "xmpp", "xms", "xor", "xorg", "xpath", "xquery", "xrandr", "xrd", "xrdp",
    "xsd", "xsl", "xslt", "xss", "xterm", "xvid", "yacc", "yaml", "yarn",
    "yml", "yum", "zig", "zip", "zlib"
};
static constexpr size_t COMMON_ENG_ABBR_COUNT = sizeof(COMMON_ENG_ABBR) / sizeof(COMMON_ENG_ABBR[0]);

static bool inEngAbbrDict(const std::string& word) {
    auto it = std::lower_bound(
        COMMON_ENG_ABBR, COMMON_ENG_ABBR + COMMON_ENG_ABBR_COUNT, word,
        [](const char* a, const std::string& b) { return std::strcmp(a, b.c_str()) < 0; }
    );
    return (it != COMMON_ENG_ABBR + COMMON_ENG_ABBR_COUNT) && (std::strcmp(*it, word.c_str()) == 0);
}

static bool isProtectedEngAbbr(const std::string& raw) {
    std::string low = toLowerAscii(raw);
    if (inEngAbbrDict(low)) return true;
    if (low.size() > 3 && low.back() == 's' && inEngAbbrDict(low.substr(0, low.size() - 1))) {
        return true;
    }
    return false;
}

// Windows 내장 CP949(KS X 1001 상용 완성형 2,350자) 테이블을 활용해 추가 메모리 없이 자연 한국어 음절 판별
static bool isNaturalKoreanWord(const std::wstring& kor) {
    if (kor.empty()) return false;
    for (wchar_t wc : kor) {
        if (wc < 0xAC00 || wc > 0xD7A3) return false;
        if (wc == L'됐' || wc == L'썅' || wc == L'쥼' || wc == L'켁' || wc == L'퀭') continue;
        char mb[4] = {};
        BOOL defUsed = FALSE;
        int len = WideCharToMultiByte(949, WC_NO_BEST_FIT_CHARS, &wc, 1, mb, sizeof(mb), nullptr, &defUsed);
        if (len != 2 || defUsed) return false;
        unsigned char lead  = (unsigned char)mb[0];
        unsigned char trail = (unsigned char)mb[1];
        if (lead < 0xB0 || lead > 0xC8 || trail < 0xA1 || trail > 0xFE) return false;
    }
    return true;
}

static bool isValidShiftInKor(const std::string& raw) {
    for (char c : raw) {
        if (c >= 'A' && c <= 'Z') {
            if (c != 'Q' && c != 'W' && c != 'E' && c != 'R' && c != 'T' && c != 'O' && c != 'P')
                return false;
        }
    }
    return true;
}

static bool isIgnoredWord(const std::string& low) {
    for (const auto& w : g_sessionIgnored) {
        if (w == low) return true;
    }
    return false;
}

// Windows 10/11 다중 스레드 입력창(탭 메모장 RichEditD2DPT, UWP CoreWindow 등) 및 포커스 창 탐색
static HWND resolveTargetWindow() {
    HWND fg = GetForegroundWindow();
    if (!fg) return nullptr;

    DWORD fgTid = GetWindowThreadProcessId(fg, nullptr);
    struct ChildSearch {
        DWORD fgTid;
        HWND focused;
        HWND fallback;
    } cs = { fgTid, nullptr, nullptr };

    EnumChildWindows(fg, [](HWND hwnd, LPARAM lParam) -> BOOL {
        if (!IsWindowVisible(hwnd)) return TRUE;
        auto* s = reinterpret_cast<ChildSearch*>(lParam);
        DWORD cTid = GetWindowThreadProcessId(hwnd, nullptr);
        if (cTid != s->fgTid) {
            GUITHREADINFO cgti = { sizeof(GUITHREADINFO) };
            if (GetGUIThreadInfo(cTid, &cgti) && cgti.hwndFocus) {
                s->focused = cgti.hwndFocus;
                return FALSE;
            }
        }
        wchar_t cls[64] = {};
        GetClassNameW(hwnd, cls, 64);
        if (!s->fallback &&
            (lstrcmpW(cls, L"RichEditD2DPT") == 0 ||
             lstrcmpW(cls, L"Windows.UI.Core.CoreWindow") == 0)) {
            s->fallback = hwnd;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&cs));

    if (cs.focused) return cs.focused;

    GUITHREADINFO gti = { sizeof(GUITHREADINFO) };
    if (GetGUIThreadInfo(fgTid, &gti) && gti.hwndFocus) {
        if (cs.fallback) {
            wchar_t fcls[64] = {};
            GetClassNameW(gti.hwndFocus, fcls, 64);
            if (lstrcmpW(fcls, L"NotepadTextBox") == 0 ||
                lstrcmpW(fcls, L"ApplicationFrameWindow") == 0) {
                return cs.fallback;
            }
        }
        return gti.hwndFocus;
    }
    return cs.fallback ? cs.fallback : fg;
}

// 현재 포그라운드 포커스 창의 한글 IME 활성 상태 확인 (IME_CMODE_NATIVE 비트 정밀 판별)
static bool queryForegroundKorMode() {
    HWND target = resolveTargetWindow();
    if (!target) return false;

    DWORD tid = GetWindowThreadProcessId(target, nullptr);
    HKL hkl = GetKeyboardLayout(tid);
    if (PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(hkl))) != LANG_KOREAN) {
        return false; // ENG(0x0409) 등 비한국어 키보드 레이아웃일 때는 영문 상태
    }

    HWND imeWnd = ImmGetDefaultIMEWnd(target);
    if (!imeWnd) return false;

    DWORD_PTR openStatus = 0;
    if (!SendMessageTimeoutW(imeWnd, WM_IME_CONTROL, 0x0005 /*IMC_GETOPENSTATUS*/, 0,
                             SMTO_ABORTIFHUNG, 30, &openStatus)) {
        return g_korMode;
    }
    if (openStatus == 0) return false;

    DWORD_PTR convMode = 0;
    if (!SendMessageTimeoutW(imeWnd, WM_IME_CONTROL, 0x0001 /*IMC_GETCONVERSIONMODE*/, 0,
                             SMTO_ABORTIFHUNG, 30, &convMode)) {
        return g_korMode;
    }
    // 한국어 IME 영문('A') 모드는 convMode == 0, 한글('가') 모드는 IME_CMODE_NATIVE(0x0001) 비트가 1
    return (convMode & 0x0001) != 0;
}

static void sendVk(WORD vk) {
    if (vk == VK_HANGUL) g_lastToggleTick = GetTickCount();
    INPUT in[2] = {};
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = vk;
    in[0].ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in[0].ki.dwExtraInfo = INJECT_TAG;
    in[1] = in[0];
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

static void ensureKoreanLayoutIfNeeded() {
    HWND target = resolveTargetWindow();
    if (!target) return;
    DWORD tid = GetWindowThreadProcessId(target, nullptr);
    HKL curHkl = GetKeyboardLayout(tid);
    if (PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(curHkl))) == LANG_KOREAN) return;

    HKL list[16] = {};
    int cnt = GetKeyboardLayoutList(16, list);
    for (int i = 0; i < cnt; ++i) {
        if (PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(list[i]))) == LANG_KOREAN) {
            PostMessageW(target, WM_INPUTLANGCHANGEREQUEST, 0, reinterpret_cast<LPARAM>(list[i]));
            Sleep(15);
            break;
        }
    }
}

static void executePendingCorrection(const PendingCorrection& job) {
    g_injecting = true;

    // 한글 조합 중 스페이스를 통과시킨 경우 조합 확정까지 짧게 대기
    if (!job.spaceBlocked) {
        Sleep(14);
    }

    int totalBack = job.backspaceCount + (job.spaceBlocked ? 0 : 1);
    std::vector<INPUT> inputs;
    inputs.reserve((totalBack + job.replacement.size() + 2) * 2);

    WORD backScan = (WORD)MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC);
    for (int i = 0; i < totalBack; ++i) {
        INPUT in = {};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = VK_BACK;
        in.ki.wScan = backScan;
        in.ki.dwExtraInfo = INJECT_TAG;
        inputs.push_back(in);
        in.ki.dwFlags = KEYEVENTF_KEYUP;
        inputs.push_back(in);
    }

    auto pushUnicode = [&](wchar_t wc) {
        INPUT in = {};
        in.type = INPUT_KEYBOARD;
        in.ki.wScan = wc;
        in.ki.dwFlags = KEYEVENTF_UNICODE;
        in.ki.dwExtraInfo = INJECT_TAG;
        inputs.push_back(in);
        in.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        inputs.push_back(in);
    };

    for (wchar_t wc : job.replacement) pushUnicode(wc);
    pushUnicode(L' ');
    SendInput((UINT)inputs.size(), inputs.data(), sizeof(INPUT));

    if (g_autoSwitchIme) {
        Sleep(10);
        if (job.fromKorToEng) {
            if (queryForegroundKorMode()) sendVk(VK_HANGUL);
            g_korMode = false;
        } else {
            ensureKoreanLayoutIfNeeded();
            if (!queryForegroundKorMode()) sendVk(VK_HANGUL);
            g_korMode = true;
        }
    } else {
        g_korMode = queryForegroundKorMode();
    }

    g_injecting = false;
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}

// 스페이스 입력 시점 단일 단어 판별 (반환값: 원본 VK_SPACE 차단 여부)
static bool evaluateAndSchedule() {
    if (g_wordPoisoned || g_buffer.empty() || g_buffer.size() > 32) return false;

    bool allKor = true, allEng = true;
    std::string raw;
    raw.reserve(g_buffer.size());

    for (const auto& ks : g_buffer) {
        raw.push_back(ks.ch);
        if (ks.wasKor) allEng = false;
        else allKor = false;
    }

    std::string low = toLowerAscii(raw);
    if (isIgnoredWord(low)) return false;

    int punctLen = (int)g_trailingPunct.size();

    // 0) 한글 모드 1글자 영단어 오타 교정 ("ㅁ " -> "a ", "ㅑ " -> "I "/"i ")
    if (allKor && raw.size() == 1) {
        if (raw[0] == 'a' || raw[0] == 'A' || raw[0] == 'I' || raw[0] == 'i') {
            std::wstring rep(1, (wchar_t)raw[0]);
            rep += g_trailingPunct;
            // 후행 문장부호가 이미 찍혔다면 조합이 확정된 상태이므로 원본 스페이스 즉시 차단 가능
            bool blockSp = (punctLen > 0);
            g_pending = { 1 + punctLen, rep, true, blockSp };
            g_lastRawCorrected = low;
            PostMessageW(g_hwnd, WM_APP_CORRECT, 0, 0);
            return blockSp;
        }
        return false;
    }

    if (raw.size() < 2) return false;

    // 1) 영문 모드에서 친 한글 오타 (예: dkssud -> 안녕, xptmxm. -> 테스트., wkfehla -> 잘됨)
    if (allEng && raw.size() >= 3) {
        if (!isValidShiftInKor(raw)) return false;

        bool allUpper = true;
        for (char c : raw) if (!(c >= 'A' && c <= 'Z')) allUpper = false;
        if (allUpper) return false; // API, HTML 등 대문자 약어 보존

        if (raw[0] >= 'A' && raw[0] <= 'Z' &&
            raw[0] != 'Q' && raw[0] != 'W' && raw[0] != 'E' && raw[0] != 'R' && raw[0] != 'T') {
            return false; // React, Google 등 고유명사 보존
        }

        if (!isKnownEnglish(raw) && !isProtectedEngAbbr(raw)) {
            bool hasIsolated = false;
            std::wstring kor = engToKor(raw, hasIsolated);
            if (!hasIsolated && isNaturalKoreanWord(kor)) {
                kor += g_trailingPunct;
                g_pending = { (int)raw.size() + punctLen, kor, false, true };
                g_lastRawCorrected = low;
                PostMessageW(g_hwnd, WM_APP_CORRECT, 0, 0);
                return true; // 영문 모드는 조합 중 글자가 없으므로 원본 스페이스 즉시 차단
            }
        }
    }

    // 2) 한글 모드에서 친 영단어 오타 (예: ㅗ디ㅣㅐ -> hello, "ㅅㄷㄴㅅ" -> "test", 햣 -> git)
    if (allKor && raw.size() >= 2) {
        bool hasIsolated = false;
        std::wstring kor = engToKor(raw, hasIsolated);
        if (isKnownEnglish(raw) && (hasIsolated || !isNaturalKoreanWord(kor))) {
            std::wstring engW;
            engW.reserve(raw.size() + g_trailingPunct.size());
            for (size_t i = 0; i < raw.size(); ++i) {
                char c = (i == 0 && raw[0] >= 'A' && raw[0] <= 'Z') ? raw[0] : low[i];
                engW.push_back((wchar_t)c);
            }
            engW += g_trailingPunct;
            bool blockSp = (punctLen > 0);
            g_pending = { (int)kor.size() + punctLen, engW, true, blockSp };
            g_lastRawCorrected = low;
            PostMessageW(g_hwnd, WM_APP_CORRECT, 0, 0);
            return blockSp;
        }
    }

    return false;
}

// 어두 여는 따옴표·괄호 및 어미 닫는 문장부호 매핑 (그 외 기호는 복합 토큰으로 간주해 변환 제외)
static bool classifyPunctuation(DWORD vk, bool shift, wchar_t& outCh, bool& canLead, bool& canTrail) {
    outCh = 0; canLead = false; canTrail = false;
    switch (vk) {
        case '1': if (shift) { outCh = L'!'; canTrail = true; return true; } return false;
        case '9': if (shift) { outCh = L'('; canLead  = true; return true; } return false;
        case '0': if (shift) { outCh = L')'; canTrail = true; return true; } return false;
        case VK_OEM_1:      outCh = shift ? L':' : L';'; canTrail = true; return true;
        case VK_OEM_COMMA:  outCh = shift ? L'<' : L','; canLead = shift; canTrail = !shift; return true;
        case VK_OEM_PERIOD: outCh = shift ? L'>' : L'.'; canTrail = true; return true;
        case VK_OEM_2:      if (shift) { outCh = L'?'; canTrail = true; return true; } return false;
        case VK_OEM_4:      outCh = shift ? L'{' : L'['; canLead  = true; return true;
        case VK_OEM_6:      outCh = shift ? L'}' : L']'; canTrail = true; return true;
        case VK_OEM_7:      outCh = shift ? L'"' : L'\''; canLead = true; canTrail = true; return true;
        default: return false;
    }
}

static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        auto* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        if (kb->dwExtraInfo == INJECT_TAG || g_injecting) {
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }
        if (handleHookHotkeys(wParam, kb->vkCode)) return 1;
        if (!g_enabled) return CallNextHookEx(g_kbHook, nCode, wParam, lParam);

        bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        if (!isDown) return CallNextHookEx(g_kbHook, nCode, wParam, lParam);

        DWORD vk = kb->vkCode;
        bool ctrlOrWin = ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ||
                          (GetAsyncKeyState(VK_LWIN)    & 0x8000) ||
                          (GetAsyncKeyState(VK_RWIN)    & 0x8000));

        // 한/영 키(VK_HANGUL) 및 101키 우측 Alt(VK_RMENU) 전환 대응
        if (!ctrlOrWin && (vk == VK_HANGUL || vk == VK_RMENU)) {
            g_korMode = !queryForegroundKorMode();
            g_lastToggleTick = GetTickCount();
            resetWordState();
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        if (ctrlOrWin || (GetAsyncKeyState(VK_MENU) & 0x8000)) {
            resetWordState();
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        if (vk == VK_BACK) {
            if (!g_wordPoisoned) {
                if (!g_trailingPunct.empty()) g_trailingPunct.pop_back();
                else if (!g_buffer.empty()) g_buffer.pop_back();
            }
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        if (vk == VK_SPACE) {
            bool blockSpace = evaluateAndSchedule();
            resetWordState();
            if (blockSpace) return 1;
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        if (vk == VK_RETURN || vk == VK_TAB || vk == VK_ESCAPE ||
            (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_DELETE) {
            resetWordState();
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

        if (vk >= 'A' && vk <= 'Z') {
            if (g_wordPoisoned) {
                return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
            }
            // 문장부호 뒤에 다시 알파벳이 이어지면(예: main.cpp, don't) 복합 토큰으로 보고 변환 제외
            if (!g_trailingPunct.empty()) {
                g_buffer.clear();
                g_trailingPunct.clear();
                g_wordPoisoned = true;
                return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
            }

            if (g_buffer.empty() && (GetTickCount() - g_lastToggleTick >= 60)) {
                g_korMode = queryForegroundKorMode();
            }

            bool caps  = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
            bool upper = g_korMode ? shift : (shift ^ caps);

            char ch = upper ? (char)vk : (char)(vk - 'A' + 'a');
            g_buffer.push_back({ ch, g_korMode });
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }

        // 숫자·기호·문장부호 처리
        if ((vk >= '0' && vk <= '9') ||
            (vk >= VK_NUMPAD0 && vk <= VK_DIVIDE) ||
            (vk >= VK_OEM_1 && vk <= VK_OEM_8)) {
            if (!g_wordPoisoned) {
                wchar_t pch = 0;
                bool canLead = false, canTrail = false;
                if (classifyPunctuation(vk, shift, pch, canLead, canTrail)) {
                    if (g_buffer.empty() && g_trailingPunct.empty() && canLead) {
                        // 단어 앞 여는 따옴표/괄호("ㅅㄷㄴㅅ, (dkssud 등)는 그대로 통과
                        return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                    }
                    if (!g_buffer.empty() && canTrail && g_trailingPunct.size() < 3) {
                        // 단어 뒤 닫는 따옴표/마침표("ㅅㄷㄴㅅ", dkssud! 등)는 후행 부호로 보존
                        g_trailingPunct.push_back(pch);
                        return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                    }
                }
                // 그 외 숫자·중간 기호(test123, v1.2, foo_bar 등)는 현재 공백 전까지 변환 비활성화
                g_buffer.clear();
                g_trailingPunct.clear();
                g_wordPoisoned = true;
            }
            return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
        }
    }
    return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
}

static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN) {
            resetWordState();
        }
    }
    return CallNextHookEx(g_msHook, nCode, wParam, lParam);
}

// 외부 .ico 파일 없이 선명한 시스템 트레이 아이콘("한" / "정") 동적 생성
static HICON createBadgeIcon(bool active) {
    const int sz = 32;
    BITMAPV5HEADER bi = {};
    bi.bV5Size        = sizeof(BITMAPV5HEADER);
    bi.bV5Width       = sz;
    bi.bV5Height      = -sz;
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask     = 0x00FF0000;
    bi.bV5GreenMask   = 0x0000FF00;
    bi.bV5BlueMask    = 0x000000FF;
    bi.bV5AlphaMask   = 0xFF000000;

    HDC screenDC = GetDC(nullptr);
    void* bits = nullptr;
    HBITMAP hColor = CreateDIBSection(screenDC, reinterpret_cast<BITMAPINFO*>(&bi),
                                      DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC memDC = CreateCompatibleDC(screenDC);
    ReleaseDC(nullptr, screenDC);

    HGDIOBJ oldBmp = SelectObject(memDC, hColor);
    DWORD* px = static_cast<DWORD*>(bits);
    DWORD bg = active ? 0xFF2563EBUL : 0xFF6B7280UL;

    for (int y = 0; y < sz; ++y) {
        for (int x = 0; x < sz; ++x) {
            int dx = (x < 5) ? (5 - x) : (x > sz - 6 ? x - (sz - 6) : 0);
            int dy = (y < 5) ? (5 - y) : (y > sz - 6 ? y - (sz - 6) : 0);
            if (dx * dx + dy * dy <= 25) px[y * sz + x] = bg;
            else px[y * sz + x] = 0x00000000UL;
        }
    }

    HFONT hFont = CreateFontW(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              HANGUL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");
    HGDIOBJ oldFont = SelectObject(memDC, hFont);
    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, RGB(255, 255, 255));

    RECT rc = { 0, 1, sz, sz };
    DrawTextW(memDC, active ? L"한" : L"정", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    for (int i = 0; i < sz * sz; ++i) {
        if ((px[i] & 0x00FFFFFFUL) != 0 && (px[i] >> 24) == 0) {
            px[i] |= 0xFF000000UL;
        }
    }

    SelectObject(memDC, oldFont);
    DeleteObject(hFont);
    SelectObject(memDC, oldBmp);
    DeleteDC(memDC);

    HBITMAP hMask = CreateBitmap(sz, sz, 1, 1, nullptr);
    ICONINFO ii = {};
    ii.fIcon    = TRUE;
    ii.hbmMask  = hMask;
    ii.hbmColor = hColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hColor);
    DeleteObject(hMask);
    return hIcon;
}

static const wchar_t* RUN_REG_KEY  = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RUN_REG_NAME = L"HanyoungAutoFix";

static bool isAutoRunEnabled() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return false;
    DWORD type = 0, cb = 0;
    bool exists = (RegQueryValueExW(hKey, RUN_REG_NAME, nullptr, &type, nullptr, &cb) == ERROR_SUCCESS);
    RegCloseKey(hKey);
    return exists;
}

static void setAutoRunEnabled(bool enable) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_REG_KEY, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS)
        return;
    if (enable) {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring quoted = L"\"" + std::wstring(path) + L"\"";
        RegSetValueExW(hKey, RUN_REG_NAME, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(quoted.c_str()),
                       (DWORD)((quoted.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, RUN_REG_NAME);
    }
    RegCloseKey(hKey);
}

// --- 한글 음절/자모 -> 두벌식 영문 키 스트로크 역변환 및 수동·블럭 교정 엔진 ---
static const char* jamoToKeys(wchar_t j) {
    switch (j) {
        case L'ㄱ': return "r";  case L'ㄲ': return "R";  case L'ㄳ': return "rt";
        case L'ㄴ': return "s";  case L'ㄵ': return "sw"; case L'ㄶ': return "sg";
        case L'ㄷ': return "e";  case L'ㄸ': return "E";  case L'ㄹ': return "f";
        case L'ㄺ': return "fr"; case L'ㄻ': return "fa"; case L'ㄼ': return "fq";
        case L'ㄽ': return "ft"; case L'ㄾ': return "fx"; case L'ㄿ': return "fv";
        case L'ㅀ': return "fg"; case L'ㅁ': return "a";  case L'ㅂ': return "q";
        case L'ㅃ': return "Q";  case L'ㅄ': return "qt"; case L'ㅅ': return "t";
        case L'ㅆ': return "T";  case L'ㅇ': return "d";  case L'ㅈ': return "w";
        case L'ㅉ': return "W";  case L'ㅊ': return "c";  case L'ㅋ': return "z";
        case L'ㅌ': return "x";  case L'ㅍ': return "v";  case L'ㅎ': return "g";
        case L'ㅏ': return "k";  case L'ㅐ': return "o";  case L'ㅑ': return "i";
        case L'ㅒ': return "O";  case L'ㅓ': return "j";  case L'ㅔ': return "p";
        case L'ㅕ': return "u";  case L'ㅖ': return "P";  case L'ㅗ': return "h";
        case L'ㅘ': return "hk"; case L'ㅙ': return "ho"; case L'ㅚ': return "hl";
        case L'ㅛ': return "y";  case L'ㅜ': return "n";  case L'ㅝ': return "nj";
        case L'ㅞ': return "np"; case L'ㅟ': return "nl"; case L'ㅠ': return "b";
        case L'ㅡ': return "m";  case L'ㅢ': return "ml"; case L'ㅣ': return "l";
        default: return nullptr;
    }
}

static std::string korToEng(const std::wstring& kor) {
    std::string out;
    out.reserve(kor.size() * 3);
    for (wchar_t wc : kor) {
        if (wc >= 0xAC00 && wc <= 0xD7A3) {
            int idx  = wc - 0xAC00;
            int cho  = idx / (21 * 28);
            int jung = (idx / 28) % 21;
            int jong = idx % 28;
            if (const char* k1 = jamoToKeys(CHO_TABLE[cho]))   out += k1;
            if (const char* k2 = jamoToKeys(JUNG_TABLE[jung])) out += k2;
            if (jong > 0) {
                if (const char* k3 = jamoToKeys(JONG_TABLE[jong])) out += k3;
            }
        } else if (const char* kj = jamoToKeys(wc)) {
            out += kj;
        } else {
            out.push_back((char)wc);
        }
    }
    return out;
}

static bool isAsciiLetter(wchar_t c) {
    return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
}
static bool isHangulOrJamo(wchar_t c) {
    return (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x3131 && c <= 0x3163);
}
static bool isLeadPunctChar(wchar_t c) {
    return c == 0x201C || c == 0x2018 || std::wcschr(L"\"'([{<", c) != nullptr;
}
static bool isTrailPunctChar(wchar_t c) {
    return c == 0x201D || c == 0x2019 || std::wcschr(L"\"')]}>.,!?:;", c) != nullptr;
}

// 단일 핵심 단어 변환 (forceSingle == true: 이전 단어 강제 양방향 교정 / false: 블럭 내 오타 단어만 보수적 교정)
static std::wstring convertCoreToken(const std::wstring& core, bool forceSingle, int* dirOut = nullptr) {
    if (dirOut) *dirOut = 0;
    if (core.empty()) return core;

    bool allAscii = true, allHangul = true, hasJamo = false;
    for (wchar_t c : core) {
        if (!isAsciiLetter(c))  allAscii  = false;
        if (!isHangulOrJamo(c)) allHangul = false;
        if (c >= 0x3131 && c <= 0x3163) hasJamo = true;
    }

    if (allAscii) {
        std::string raw(core.begin(), core.end());
        std::string low = toLowerAscii(raw);
        if (!forceSingle && isIgnoredWord(low)) return core;

        bool hasIso = false;
        std::wstring kor = engToKor(raw, hasIso);
        if (forceSingle) {
            if (dirOut) *dirOut = 1;
            return kor;
        }
        if (raw.size() >= 3 && isValidShiftInKor(raw)) {
            bool allUpper = true;
            for (char c : raw) if (!(c >= 'A' && c <= 'Z')) allUpper = false;
            bool capProper = (raw[0] >= 'A' && raw[0] <= 'Z' &&
                              raw[0] != 'Q' && raw[0] != 'W' && raw[0] != 'E' &&
                              raw[0] != 'R' && raw[0] != 'T');
            if (!allUpper && !capProper && !isKnownEnglish(raw) && !isProtectedEngAbbr(raw) &&
                !hasIso && isNaturalKoreanWord(kor)) {
                if (dirOut) *dirOut = 1;
                return kor;
            }
        }
        return core;
    }

    if (allHangul) {
        std::string raw = korToEng(core);
        std::string low = toLowerAscii(raw);
        if (!forceSingle && isIgnoredWord(low)) return core;

        auto makeEngW = [&]() {
            std::wstring w;
            w.reserve(raw.size());
            for (size_t i = 0; i < raw.size(); ++i) {
                char c = (i == 0 && raw[0] >= 'A' && raw[0] <= 'Z') ? raw[0] : low[i];
                w.push_back((wchar_t)c);
            }
            return w;
        };

        if (forceSingle) {
            if (dirOut) *dirOut = -1;
            return makeEngW();
        }
        if (raw.size() == 1 && (raw[0] == 'a' || raw[0] == 'A' || raw[0] == 'I' || raw[0] == 'i')) {
            if (dirOut) *dirOut = -1;
            return std::wstring(1, (wchar_t)raw[0]);
        }
        if (raw.size() >= 2 && isKnownEnglish(raw) && (hasJamo || !isNaturalKoreanWord(core))) {
            if (dirOut) *dirOut = -1;
            return makeEngW();
        }
    }
    return core;
}

static std::wstring transformBlockText(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size());
    size_t i = 0, n = text.size();
    while (i < n) {
        if (std::iswspace(text[i])) { out.push_back(text[i++]); continue; }
        size_t j = i;
        while (j < n && !std::iswspace(text[j])) ++j;

        size_t l = i, r = j;
        while (l < r && isLeadPunctChar(text[l])) ++l;
        while (r > l && isTrailPunctChar(text[r - 1])) --r;

        out.append(text, i, l - i);
        out += convertCoreToken(text.substr(l, r - l), false);
        out.append(text, r, j - r);
        i = j;
    }
    return out;
}

static std::wstring transformLastWordInSlice(const std::wstring& slice, int& dirOut) {
    dirOut = 0;
    int r = (int)slice.size();
    while (r > 0 && (std::iswspace(slice[r - 1]) || isTrailPunctChar(slice[r - 1]))) --r;
    if (r <= 0) return slice;

    int l = r;
    if (isAsciiLetter(slice[r - 1])) {
        while (l > 0 && isAsciiLetter(slice[l - 1])) --l;
    } else if (isHangulOrJamo(slice[r - 1])) {
        while (l > 0 && isHangulOrJamo(slice[l - 1])) --l;
    } else {
        return slice;
    }

    std::wstring converted = convertCoreToken(slice.substr(l, r - l), true, &dirOut);
    return slice.substr(0, l) + converted + slice.substr(r);
}

static void clearClipboardSafe() {
    for (int i = 0; i < 8; ++i) {
        if (OpenClipboard(g_hwnd)) {
            EmptyClipboard();
            CloseClipboard();
            return;
        }
        Sleep(8);
    }
}

static bool readClipboardText(std::wstring& out, bool rejectEmptyLineCopy = false) {
    out.clear();
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return false;
    for (int i = 0; i < 8; ++i) {
        if (OpenClipboard(g_hwnd)) {
            if (rejectEmptyLineCopy) {
                UINT vsCodeFmt = RegisterClipboardFormatW(L"vscode-editor-data");
                if (vsCodeFmt && IsClipboardFormatAvailable(vsCodeFmt)) {
                    HANDLE hVs = GetClipboardData(vsCodeFmt);
                    if (hVs) {
                        const char* p = static_cast<const char*>(GlobalLock(hVs));
                        bool emptySel = (p && std::strstr(p, "\"isFromEmptySelection\":true") != nullptr);
                        GlobalUnlock(hVs);
                        if (emptySel) { CloseClipboard(); return false; }
                    }
                }
                UINT vsIdeFmt = RegisterClipboardFormatW(L"VisualStudioEditorOperationsLineCutCopyClipboardTag");
                if (vsIdeFmt && IsClipboardFormatAvailable(vsIdeFmt)) {
                    CloseClipboard();
                    return false;
                }
            }
            HANDLE hData = GetClipboardData(CF_UNICODETEXT);
            if (hData) {
                const wchar_t* src = static_cast<const wchar_t*>(GlobalLock(hData));
                if (src) out = src;
                GlobalUnlock(hData);
            }
            CloseClipboard();
            return !out.empty();
        }
        Sleep(8);
    }
    return false;
}

static bool writeClipboardText(const std::wstring& text) {
    for (int i = 0; i < 8; ++i) {
        if (OpenClipboard(g_hwnd)) {
            EmptyClipboard();
            size_t bytes = (text.size() + 1) * sizeof(wchar_t);
            HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hMem) {
                void* dst = GlobalLock(hMem);
                if (dst) std::memcpy(dst, text.c_str(), bytes);
                GlobalUnlock(hMem);
                SetClipboardData(CF_UNICODETEXT, hMem);
            }
            CloseClipboard();
            return hMem != nullptr;
        }
        Sleep(8);
    }
    return false;
}

static void sendKeyStep(WORD vk, bool down, bool extended = false) {
    INPUT in = {};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | (extended ? KEYEVENTF_EXTENDEDKEY : 0);
    in.ki.dwExtraInfo = INJECT_TAG;
    SendInput(1, &in, sizeof(INPUT));
}

static void sendChordKey(bool withCtrl, bool withShift, WORD vk) {
    bool ext = (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_HOME || vk == VK_END);
    if (withCtrl)  { sendKeyStep(VK_LCONTROL, true); Sleep(4); }
    if (withShift) { sendKeyStep(VK_LSHIFT,   true); Sleep(4); }
    sendKeyStep(vk, true, ext);
    Sleep(4);
    sendKeyStep(vk, false, ext);
    if (withShift) { Sleep(4); sendKeyStep(VK_LSHIFT,   false); }
    if (withCtrl)  { Sleep(4); sendKeyStep(VK_LCONTROL, false); }
}

static void waitForPhysicalModifiersRelease() {
    // Alt 해제 시 상단 메뉴바(SC_KEYMENU) 포커스 이동 방지
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) {
        sendKeyStep(0xE8, true);
        sendKeyStep(0xE8, false);
    }
    for (int i = 0; i < 45; ++i) {
        if (!((GetAsyncKeyState(VK_CONTROL) & 0x8000) ||
              (GetAsyncKeyState(VK_SHIFT)   & 0x8000) ||
              (GetAsyncKeyState(VK_MENU)    & 0x8000))) {
            Sleep(10);
            return;
        }
        Sleep(10);
    }
    sendKeyStep(0xE8, true);
    sendKeyStep(0xE8, false);
    const WORD mods[] = { VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_RMENU };
    for (WORD m : mods) sendKeyStep(m, false);
    Sleep(15);
}

static bool copySelectionText(std::wstring& out, bool rejectEmptyLineCopy) {
    out.clear();
    DWORD seqBefore = GetClipboardSequenceNumber();
    sendChordKey(true, false, 'C');
    for (int i = 0; i < 14; ++i) {
        Sleep(10);
        if (GetClipboardSequenceNumber() != seqBefore) {
            Sleep(6);
            return readClipboardText(out, rejectEmptyLineCopy);
        }
    }
    return false;
}

static std::wstring transformSelectedText(const std::wstring& selected) {
    std::wstring fixed = transformBlockText(selected);
    if (fixed != selected) return fixed;

    // 1단어만 단독 선택한 경우에는 강제 양방향 변환 허용
    size_t l = 0, r = selected.size();
    while (l < r && (std::iswspace(selected[l]) || isLeadPunctChar(selected[l]))) ++l;
    while (r > l && (std::iswspace(selected[r - 1]) || isTrailPunctChar(selected[r - 1]))) --r;
    if (l < r) {
        bool singleToken = true;
        for (size_t k = l; k < r; ++k) {
            if (std::iswspace(selected[k])) { singleToken = false; break; }
        }
        if (singleToken) {
            std::wstring sub = selected.substr(l, r - l);
            std::wstring converted = convertCoreToken(sub, true);
            if (converted != sub) return selected.substr(0, l) + converted + selected.substr(r);
        }
    }
    return fixed;
}

static DWORD WINAPI manualCorrectionThreadProc(LPVOID) {
    resetWordState();
    waitForPhysicalModifiersRelease();
    g_injecting = true;

    std::wstring oldClip;
    bool hadOldClip = readClipboardText(oldClip, false);
    bool didPaste = false;

    std::wstring selected;
    if (copySelectionText(selected, true)) {
        // 선택 블럭이 있는 경우: 블럭 전체 확인 후 필요한 단어 교정 (단일 단어 선택 시 강제 양방향 교정)
        std::wstring fixed = transformSelectedText(selected);
        if (fixed != selected && writeClipboardText(fixed)) {
            Sleep(15);
            sendChordKey(true, false, 'V');
            didPaste = true;
        }
    } else {
        // 선택 블럭이 없는 경우: 조합 확정 후 바로 이전 단어 선택·교정
        bool wasKor = queryForegroundKorMode();
        if (wasKor) { sendVk(VK_HANGUL); Sleep(25); }

        sendChordKey(true, true, VK_LEFT);
        Sleep(20);
        std::wstring slice;
        copySelectionText(slice, false);

        bool hasLetter = false, hasNewline = false;
        for (wchar_t c : slice) {
            if (isAsciiLetter(c) || isHangulOrJamo(c)) hasLetter = true;
            if (c == L'\r' || c == L'\n') hasNewline = true;
        }
        if (!slice.empty() && !hasLetter && !hasNewline && slice.size() <= 8) {
            sendChordKey(true, true, VK_LEFT);
            Sleep(20);
            copySelectionText(slice, false);
        }

        int dir = 0;
        std::wstring fixed = transformLastWordInSlice(slice, dir);
        if (dir != 0 && fixed != slice && writeClipboardText(fixed)) {
            Sleep(15);
            sendChordKey(true, false, 'V');
            didPaste = true;
            Sleep(40);
            if (g_autoSwitchIme) {
                if (dir > 0) { ensureKoreanLayoutIfNeeded(); if (!queryForegroundKorMode()) sendVk(VK_HANGUL); }
                else         { if (queryForegroundKorMode()) sendVk(VK_HANGUL); }
            } else if (wasKor != queryForegroundKorMode()) {
                sendVk(VK_HANGUL);
            }
        } else {
            if (!slice.empty()) { sendChordKey(false, false, VK_RIGHT); Sleep(15); }
            if (wasKor != queryForegroundKorMode()) sendVk(VK_HANGUL);
        }
    }

    if (didPaste) Sleep(180);
    if (hadOldClip) writeClipboardText(oldClip);
    else if (didPaste) clearClipboardSafe();

    g_korMode = queryForegroundKorMode();
    g_injecting = false;
    InterlockedExchange(&g_manualBusy, 0);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    return 0;
}

static void triggerManualCorrectionAsync() {
    if (g_injecting) return;
    if (InterlockedCompareExchange(&g_manualBusy, 1, 0) != 0) return;
    HANDLE hThread = CreateThread(nullptr, 65536, manualCorrectionThreadProc, nullptr, 0, nullptr);
    if (hThread) CloseHandle(hThread);
    else InterlockedExchange(&g_manualBusy, 0);
}

static bool handleHookHotkeys(WPARAM wParam, DWORD vk) {
    bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    if (!isDown) {
        if (vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_CONTROL) g_ctrlHangulTick = 0;
        return false;
    }

    bool ctrl  = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetAsyncKeyState(VK_SHIFT)   & 0x8000) != 0;
    bool alt   = ((GetAsyncKeyState(VK_MENU)   & 0x8000) != 0) ||
                 ((GetAsyncKeyState(VK_RMENU)  & 0x8000) != 0) ||
                 ((GetAsyncKeyState(VK_HANGUL) & 0x8000) != 0);

    // 한국어 키보드에서 Ctrl + 우측 한/영키(VK_HANGUL) + Space 입력 시 한/영 전환 방지 및 보조 감지
    if (g_manualHkPreset == 0 && ctrl && !shift && vk == VK_HANGUL) {
        g_ctrlHangulTick = GetTickCount();
        return true;
    }

    bool hit = false;
    switch (g_manualHkPreset) {
        case 0: hit = (vk == VK_SPACE) && ctrl && !shift &&
                      (alt || (g_ctrlHangulTick && (GetTickCount() - g_ctrlHangulTick < 1500))); break;
        case 1: hit = (vk == VK_SPACE) && ctrl && shift && !alt; break;
        case 2: hit = (vk == VK_PAUSE) && !ctrl && !shift && !alt; break;
        case 3: hit = (vk == VK_F8)    && !ctrl && !shift && !alt; break;
    }
    if (hit) {
        resetWordState();
        triggerManualCorrectionAsync();
        return true;
    }
    return false;
}

static const wchar_t* manualHotkeyLabel() {
    switch (g_manualHkPreset) {
        case 1:  return L"Ctrl+Shift+Space";
        case 2:  return L"Pause";
        case 3:  return L"F8";
        default: return L"Ctrl+Alt+Space";
    }
}

static void registerManualHotkey(HWND hwnd, int preset) {
    UnregisterHotKey(hwnd, HOTKEY_MANUAL_ID);
    g_manualHkPreset = preset;
    g_ctrlHangulTick = 0;
}

static void updateTrayState() {
    g_nid.hIcon = g_enabled ? g_hIconActive : g_hIconPaused;
    std::wstring tip = std::wstring(L"한영 바로쓰기 — 자동수정 ") +
                       (g_enabled ? L"ON" : L"OFF") +
                       L" / 수동교정(" + manualHotkeyLabel() + L")";
    wcsncpy_s(g_nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void showTrayContextMenu(HWND hwnd) {
    POINT pt;
    GetCursorPos(&pt);
    HMENU hMenu = CreatePopupMenu();

    AppendMenuW(hMenu, MF_STRING, ID_TRAY_AUTO_ON,  L"자동 수정: 켜기 (ON)");
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_AUTO_OFF, L"자동 수정: 끄기 (OFF — 단축키 교정만)");
    CheckMenuRadioItem(hMenu, ID_TRAY_AUTO_ON, ID_TRAY_AUTO_OFF,
                       g_enabled ? ID_TRAY_AUTO_ON : ID_TRAY_AUTO_OFF, MF_BYCOMMAND);

    HMENU hHkMenu = CreatePopupMenu();
    AppendMenuW(hHkMenu, MF_STRING, ID_HK_CTRL_ALT_SP,   L"Ctrl + Alt + Space (기본)");
    AppendMenuW(hHkMenu, MF_STRING, ID_HK_CTRL_SHIFT_SP, L"Ctrl + Shift + Space");
    AppendMenuW(hHkMenu, MF_STRING, ID_HK_PAUSE,         L"Pause / Break");
    AppendMenuW(hHkMenu, MF_STRING, ID_HK_F8,            L"F8 (단독 키)");
    CheckMenuRadioItem(hHkMenu, ID_HK_CTRL_ALT_SP, ID_HK_F8,
                       ID_HK_CTRL_ALT_SP + g_manualHkPreset, MF_BYCOMMAND);

    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hHkMenu), L"수동·블럭 교정 단축키 선택");
    AppendMenuW(hMenu, MF_STRING | (g_autoSwitchIme ? MF_CHECKED : 0),
                ID_TRAY_AUTOSW, L"교정 후 한/영 자동 전환");

    if (!g_lastRawCorrected.empty()) {
        std::wstring wraw(g_lastRawCorrected.begin(), g_lastRawCorrected.end());
        std::wstring label = L"방금 교정 단어 예외 등록 (\"" + wraw + L"\")";
        AppendMenuW(hMenu, MF_STRING, ID_TRAY_IGNORE, label.c_str());
    }

    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING | (isAutoRunEnabled() ? MF_CHECKED : 0),
                ID_TRAY_AUTORUN, L"윈도우 시작 시 자동 실행");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"종료");

    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_APP_CORRECT:
            executePendingCorrection(g_pending);
            return 0;

        case WM_APP_MANUAL_FIX:
            triggerManualCorrectionAsync();
            return 0;

        case WM_HOTKEY:
            if (wParam == HOTKEY_TOGGLE_ID) {
                g_enabled = !g_enabled;
                resetWordState();
                updateTrayState();
            } else if (wParam == HOTKEY_MANUAL_ID) {
                triggerManualCorrectionAsync();
            }
            return 0;

        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                showTrayContextMenu(hwnd);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                g_enabled = !g_enabled;
                resetWordState();
                updateTrayState();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_TRAY_TOGGLE:      g_enabled = !g_enabled; resetWordState(); updateTrayState(); break;
                case ID_TRAY_AUTO_ON:     g_enabled = true;  resetWordState(); updateTrayState(); break;
                case ID_TRAY_AUTO_OFF:    g_enabled = false; resetWordState(); updateTrayState(); break;
                case ID_HK_CTRL_ALT_SP:   registerManualHotkey(hwnd, 0); updateTrayState(); break;
                case ID_HK_CTRL_SHIFT_SP: registerManualHotkey(hwnd, 1); updateTrayState(); break;
                case ID_HK_PAUSE:         registerManualHotkey(hwnd, 2); updateTrayState(); break;
                case ID_HK_F8:            registerManualHotkey(hwnd, 3); updateTrayState(); break;
                case ID_TRAY_AUTOSW:      g_autoSwitchIme = !g_autoSwitchIme; break;
                case ID_TRAY_IGNORE:
                    if (!g_lastRawCorrected.empty() && !isIgnoredWord(g_lastRawCorrected)) {
                        g_sessionIgnored.push_back(g_lastRawCorrected);
                        g_lastRawCorrected.clear();
                    }
                    break;
                case ID_TRAY_AUTORUN:     setAutoRunEnabled(!isAutoRunEnabled()); break;
                case ID_TRAY_EXIT:        DestroyWindow(hwnd); break;
            }
            return 0;

        case WM_DESTROY:
            UnregisterHotKey(hwnd, HOTKEY_TOGGLE_ID);
            UnregisterHotKey(hwnd, HOTKEY_MANUAL_ID);
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\HanyoungAutoFixTrayMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = L"HanyoungAutoFixTrayClass";
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"HanyoungAutoFix", 0,
                             0, 0, 0, 0, HWND_MESSAGE, nullptr, hInstance, nullptr);

    g_hIconActive = createBadgeIcon(true);
    g_hIconPaused = createBadgeIcon(false);
    if (!g_hIconActive) g_hIconActive = LoadIconW(nullptr, IDI_APPLICATION);
    if (!g_hIconPaused) g_hIconPaused = LoadIconW(nullptr, IDI_APPLICATION);

    g_nid.cbSize           = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd             = g_hwnd;
    g_nid.uID              = 1;
    g_nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon            = g_hIconActive;
    wcscpy_s(g_nid.szTip, L"한영 바로쓰기 — 작동 중 (Ctrl+Alt+H)");
    Shell_NotifyIconW(NIM_ADD, &g_nid);


    RegisterHotKey(g_hwnd, HOTKEY_TOGGLE_ID, MOD_CONTROL | MOD_ALT, 'H');
    registerManualHotkey(g_hwnd, g_manualHkPreset);
    updateTrayState();

    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInstance, 0);
    g_msHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, hInstance, 0);

    // 초기 워킹셋(메모리 점유율) 최소화
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_kbHook) UnhookWindowsHookEx(g_kbHook);
    if (g_msHook) UnhookWindowsHookEx(g_msHook);
    if (g_hIconActive) DestroyIcon(g_hIconActive);
    if (g_hIconPaused) DestroyIcon(g_hIconPaused);
    if (hMutex) CloseHandle(hMutex);
    return 0;
}
