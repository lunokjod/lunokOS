// **The XHTML of a chapter, word by word** (docs/46, A2) — the implementation, and the one table of this file
// that is a decision and not a translation: the letters of Latin-1 and the punctuation that stands in for the
// marks a Latin-1 face cannot carry.
#include "epub/html.h"

#include <string.h>

namespace epub {

namespace {

char lower_char(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

bool is_alnum(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

bool is_space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

void lower_copy(const char* in, int32_t len, char* out, int32_t cap) {
  int32_t n = 0;
  for (int32_t i = 0; i < len && n < cap - 1; ++i) out[n++] = lower_char(in[i]);
  out[n] = 0;
}

// **The value of one attribute, searched the way the script of the paper searched it.** The name is matched
// case-insensitively anywhere in the tag and has to be followed by optional spaces and `=`, which is what the
// Lua patterns did; the value is copied **as it is**, because an entry of a zip is not lowercased (and
// `xlink:href` matches `href`, which is wanted).
bool attr_value(const char* raw, int32_t raw_len, const char* name, char* out, int32_t cap) {
  const int32_t name_len = static_cast<int32_t>(strlen(name));

  for (int32_t i = 0; i + name_len < raw_len; ++i) {
    int32_t k = 0;
    while (k < name_len && lower_char(raw[i + k]) == name[k]) ++k;
    if (k != name_len) continue;

    int32_t j = i + name_len;
    while (j < raw_len && is_space(raw[j])) ++j;
    if (j >= raw_len || raw[j] != '=') continue;
    ++j;
    while (j < raw_len && is_space(raw[j])) ++j;
    if (j >= raw_len) continue;

    const char quote = raw[j];
    if (quote != '"' && quote != '\'') continue;
    ++j;

    int32_t n = 0;
    while (j < raw_len && raw[j] != quote) {
      if (n < cap - 1) out[n++] = raw[j];
      ++j;
    }
    out[n] = 0;
    return true;
  }

  return false;
}

// **The value of an attribute, with the name whole** (1.1.48): the same as `attr_value` and with one more rule — the name has
// to begin where an attribute begins, after a space or at the front of the tag. Without it, `data-valid="1"` answers as an
// **`id`** (the four letters `id` are the end of `valid` and the `=` comes after them) and a book of today has `data-*` in
// every chapter. `attr_value` cannot be tightened because `xlink:href` **is** wanted and a picture is found by `href`
// (docs/46, docs/70).
bool attr_value_whole(const char* raw, int32_t raw_len, const char* name, char* out, int32_t cap) {
  const int32_t name_len = static_cast<int32_t>(strlen(name));

  for (int32_t i = 0; i + name_len < raw_len; ++i) {
    if (i > 0 && !is_space(raw[i - 1]) && raw[i - 1] != '/') continue;

    int32_t k = 0;
    while (k < name_len && lower_char(raw[i + k]) == name[k]) ++k;
    if (k != name_len) continue;

    int32_t j = i + name_len;
    while (j < raw_len && is_space(raw[j])) ++j;
    if (j >= raw_len || raw[j] != '=') continue;
    ++j;
    while (j < raw_len && is_space(raw[j])) ++j;
    if (j >= raw_len) continue;

    const char quote = raw[j];
    if (quote != '"' && quote != '\'') continue;
    ++j;

    int32_t n = 0;
    while (j < raw_len && raw[j] != quote) {
      if (n < cap - 1) out[n++] = raw[j];
      ++j;
    }
    out[n] = 0;
    return true;
  }

  return false;
}

// **`float: left` (or right) inside a style.** The value is lowercased first: a float is the only thing a page
// takes from a style while the CSS of the book is ignored, and the case of `LEFT` is not information.
bool style_floats(const char* style, bool* right) {
  char low[96];
  lower_copy(style, static_cast<int32_t>(strlen(style)), low, static_cast<int32_t>(sizeof(low)));

  const char* p = strstr(low, "float");
  if (p == nullptr) return false;

  p += 5;
  while (*p == ' ') ++p;
  if (*p != ':') return false;
  ++p;
  while (*p == ' ') ++p;

  if (strncmp(p, "left", 4) == 0) {
    *right = false;
    return true;
  }
  if (strncmp(p, "right", 5) == 0) {
    *right = true;
    return true;
  }

  return false;
}

// **The blocks a page has to start again for.** The list is the paper project's, which is the list of the
// tags a book of this house actually uses: the paragraphs, the titles, the lists, the quotation, the figure
// and its caption, the code block, and the two halves of a definition list (`dt` is the term and `dd` is what
// it means, indented under it —they were missing once and a whole definition list came out as one paragraph—).
bool is_block_tag(const char* name) {
  static const char* const kBlocks[] = {
      "p",    "div",   "br",   "hr",    "li",     "tr",     "td",         "th",
      "table", "ul",   "ol",   "h1",    "h2",     "h3",     "h4",         "h5",
      "h6",   "section", "article", "header", "footer", "blockquote", "pre", "figure",
      "figcaption", "dl", "dt", "dd",
  };

  for (unsigned i = 0; i < sizeof(kBlocks) / sizeof(kBlocks[0]); ++i) {
    if (strcmp(name, kBlocks[i]) == 0) return true;
  }

  return false;
}

// **One code of the text, and the byte of the face that stands for it** —or 0 when it paints nothing—.
struct Stand_in {
  uint32_t code;
  uint8_t byte;
};

// **The marks a Latin-1 face cannot carry** (0.128.0). A book is written in UTF-8 and its punctuation is the
// typographer's: the dashes, the curly quotes, the ellipsis and the bullet. The face of the book is Latin-1
// and the pipeline is one byte per character, so each of them is turned into the letter that means it —a long
// dash painted as `?` would be worse than a short one—. The soft hyphen paints nothing and is dropped, and
// the no-break space becomes a space: a word of a page is broken where the book breaks it, and this reader
// does not break a line on a space anyway.
const Stand_in kStandIns[] = {
    {0x2010, '-'},  {0x2011, '-'},  {0x2013, '-'},  {0x2014, '-'},  {0x2212, '-'},
    {0x2018, '\''}, {0x2019, '\''}, {0x201A, '\''}, {0x201B, '\''}, {0x2032, '\''},
    {0x201C, '"'},  {0x201D, '"'},  {0x201E, '"'},  {0x201F, '"'},  {0x2033, '"'},
    {0x2026, '.'},   {0x2022, 0xB7}, {0x00A0, ' '},  {0x00AD, 0},    {0x2007, ' '},
    {0x2009, ' '},   {0x200A, ' '},  {0x202F, ' '},  {0x20AC, 'E'},  {0x2116, 'N'},
    {0x2122, 'T'},   {0x2039, 0xAB}, {0x203A, 0xBB}, {0x0152, 'O'},  {0x0153, 'o'},
    {0x0160, 'S'},   {0x0161, 's'},  {0x0178, 'Y'},  {0x017D, 'Z'},  {0x017E, 'z'},
    {0x0192, 'f'},   {0x02C6, '^'},  {0x02DC, '~'},  {0x02C7, 'v'},  {0x02D8, 'v'},
    {0x02D9, '.'},   {0x02DA, 'o'},
};

// **The C1 range, which in an old book is Windows-1252 and not Latin-1.** A chapter of the nineties writes
// its apostrophe as `&#146;` and its dash as `&#150;`, and those numbers are the bytes of cp1252; a reader
// that painted them as question marks would fill a page of an old book with question marks. Zero is a byte
// that cp1252 does not use either.
const uint32_t kCp1252[32] = {
    0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,  // 0x80
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017D, 0,       // 0x88
    0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,  // 0x90
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178,  // 0x98
};

struct Entity {
  const char* name;
  uint32_t code;  // 0: a mark that paints nothing (`&shy;`)
};

// **The entities**: the five of the XML, every letter of Latin-1, the punctuation a book uses, the symbols of Latin-1
// that a book of recipes or of physics writes (`&frac12;` is `0xBD` and `&micro;` is `0xB5`), the named marks of the
// ASCII that a sloppy file writes as a name (`&percnt;`, `&lpar;`), and **the Greek and the mathematics**, which the face
// cannot paint: those go through the same door as any other code it does not carry —one `?`— and that is better than a
// page that prints `&alpha;` in the middle of a sentence (docs/46, A2).
//
// **A name that is not real stays as it was written**, and that is why every one of these is a name of the HTML5 list and
// nothing invented: `&eacute;` was once missing and a Catalan book painted `caf&eacute;` on the glass, so what
// is added is what a book writes for real, not what would seem useful.
const Entity kEntities[] = {
    {"amp", '&'},          {"lt", '<'},           {"gt", '>'},
    {"quot", '"'},         {"apos", '\''},        {"nbsp", 0xA0},
    {"shy", 0},            {"mdash", 0x2014},     {"ndash", 0x2013},
    {"hellip", 0x2026},    {"middot", 0xB7},      {"laquo", 0xAB},
    {"raquo", 0xBB},       {"ldquo", 0x201C},     {"rdquo", 0x201D},
    {"lsquo", 0x2018},     {"rsquo", 0x2019},     {"copy", 0xA9},
    {"reg", 0xAE},         {"deg", 0xB0},         {"euro", 0x20AC},
    {"sect", 0xA7},        {"para", 0xB6},        {"plusmn", 0xB1},
    {"times", 0xD7},       {"divide", 0xF7},      {"bull", 0x2022},
    {"aacute", 0xE1},      {"agrave", 0xE0},      {"acirc", 0xE2},
    {"atilde", 0xE3},      {"auml", 0xE4},        {"aring", 0xE5},
    {"aelig", 0xE6},       {"ccedil", 0xE7},      {"egrave", 0xE8},
    {"eacute", 0xE9},      {"ecirc", 0xEA},       {"euml", 0xEB},
    {"igrave", 0xEC},      {"iacute", 0xED},      {"icirc", 0xEE},
    {"iuml", 0xEF},        {"ntilde", 0xF1},      {"ograve", 0xF2},
    {"oacute", 0xF3},      {"ocirc", 0xF4},       {"otilde", 0xF5},
    {"ouml", 0xF6},        {"oslash", 0xF8},      {"ugrave", 0xF9},
    {"uacute", 0xFA},      {"ucirc", 0xFB},       {"uuml", 0xFC},
    {"yacute", 0xFD},      {"yuml", 0xFF},        {"szlig", 0xDF},
    {"Aacute", 0xC1},      {"Agrave", 0xC0},      {"Acirc", 0xC2},
    {"Atilde", 0xC3},      {"Auml", 0xC4},        {"Aring", 0xC5},
    {"AElig", 0xC6},       {"Ccedil", 0xC7},      {"Egrave", 0xC8},
    {"Eacute", 0xC9},      {"Ecirc", 0xCA},       {"Euml", 0xCB},
    {"Igrave", 0xCC},      {"Iacute", 0xCD},      {"Icirc", 0xCE},
    {"Iuml", 0xCF},        {"Ntilde", 0xD1},      {"Ograve", 0xD2},
    {"Oacute", 0xD3},      {"Ocirc", 0xD4},       {"Otilde", 0xD5},
    {"Ouml", 0xD6},        {"Oslash", 0xD8},      {"Ugrave", 0xD9},
    {"Uacute", 0xDA},      {"Ucirc", 0xDB},       {"Uuml", 0xDC},
    {"Yacute", 0xDD},      {"OElig", 0x0152},     {"oelig", 0x0153},
    {"scaron", 0x0161},    {"Scaron", 0x0160},    {"Yuml", 0x0178},
    {"fnof", 'f'},         {"permil", '%'},       {"prime", '\''},
    {"Prime", '"'},        {"dagger", '+'},       {"Dagger", '+'},
    {"sbquo", 0x201A},     {"bdquo", 0x201E},     {"lsaquo", 0x2039},
    {"rsaquo", 0x203A},    {"trade", 0x2122},     {"larr", '<'},
    {"rarr", '>'},         {"harr", '-'},         {"uarr", '^'},
    {"darr", 'v'},         {"infin", '8'},        {"ne", '!'},
    {"le", '<'},           {"ge", '>'},           {"minus", '-'},
    {"emsp", ' '},         {"ensp", ' '},         {"thinsp", ' '},
    {"zwnj", 0},           {"zwj", 0},            {"lrm", 0},
    {"rlm", 0},            {"frac12", 0xBD},      {"frac14", 0xBC},
    {"frac34", 0xBE},      {"sup1", 0xB9},        {"sup2", 0xB2},
    {"sup3", 0xB3},        {"iexcl", 0xA1},       {"iquest", 0xBF},
    {"micro", 0xB5},       {"ordf", 0xAA},        {"ordm", 0xBA},
    {"not", 0xAC},         {"macr", 0xAF},        {"acute", 0xB4},
    {"cedil", 0xB8},       {"uml", 0xA8},         {"curren", 0xA4},
    {"brvbar", 0xA6},      {"cent", 0xA2},        {"pound", 0xA3},
    {"yen", 0xA5},         {"thorn", 0xFE},       {"eth", 0xF0},
    {"ETH", 0xD0},         {"THORN", 0xDE},       {"oline", '-'},
    {"lowbar", '_'},       {"tilde", '~'},        {"frasl", '/'},
    {"angst", 0xC5},       {"square", '#'},       {"percnt", '%'},
    {"dollar", '$'},       {"lowast", '*'},       {"plus", '+'},
    {"equals", '='},       {"num", '#'},          {"commat", '@'},
    {"excl", '!'},         {"quest", '?'},        {"colon", ':'},
    {"semi", ';'},         {"comma", ','},        {"period", '.'},
    {"sol", '/'},          {"bsol", '\\'},        {"lpar", '('},
    {"rpar", ')'},         {"lsqb", '['},         {"rsqb", ']'},
    {"lcub", '{'},         {"rcub", '}'},         {"verbar", '|'},
    {"vert", '|'},         {"grave", '`'},        {"Hat", '^'},
    {"lsquor", 0x201A},    {"ldquor", 0x201E},    {"hyphen", '-'},
    {"dash", '-'},         {"nbhy", '-'},         {"horbar", '-'},
    {"dots", 0x2026},      {"mldr", 0x2026},      {"bullet", 0x2022},
    {"centerdot", 0xB7},   {"sdot", 0xB7},        {"alpha", 0x3B1},
    {"beta", 0x3B2},       {"gamma", 0x3B3},      {"delta", 0x3B4},
    {"epsilon", 0x3B5},    {"zeta", 0x3B6},       {"eta", 0x3B7},
    {"theta", 0x3B8},      {"iota", 0x3B9},       {"kappa", 0x3BA},
    {"lambda", 0x3BB},     {"mu", 0x3BC},         {"nu", 0x3BD},
    {"xi", 0x3BE},         {"omicron", 0x3BF},    {"pi", 0x3C0},
    {"rho", 0x3C1},        {"sigma", 0x3C3},      {"tau", 0x3C4},
    {"upsilon", 0x3C5},    {"phi", 0x3C6},        {"chi", 0x3C7},
    {"psi", 0x3C8},        {"omega", 0x3C9},      {"Alpha", 0x391},
    {"Beta", 0x392},       {"Gamma", 0x393},      {"Delta", 0x394},
    {"Theta", 0x398},      {"Lambda", 0x39B},     {"Pi", 0x3A0},
    {"Sigma", 0x3A3},      {"Phi", 0x3A6},        {"Psi", 0x3A8},
    {"Omega", 0x3A9},      {"sum", 0x2211},       {"prod", 0x220F},
    {"radic", 0x221A},     {"int", 0x222B},       {"asymp", 0x2248},
    {"equiv", 0x2261},     {"oplus", 0x2295},     {"otimes", 0x2297},
    {"perp", 0x22A5},      {"angle", 0x2220},     {"there4", 0x2234},
    {"sim", 0x223C},       {"prop", 0x221D},      {"forall", 0x2200},
    {"exist", 0x2203},     {"empty", 0x2205},     {"nabla", 0x2207},
    {"isin", 0x2208},      {"notin", 0x2209},     {"cap", 0x2229},
    {"cup", 0x222A},       {"sub", 0x2282},       {"sup", 0x2283},
    {"hArr", 0x21D4},      {"rArr", 0x21D2},      {"lArr", 0x21D0},
    {"uArr", 0x21D1},      {"dArr", 0x21D3},      {"uparrow", '^'},
    {"downarrow", 'v'},
};

// The code of a named or numeric entity, or false when this reader does not know it.
bool entity_code(const char* name, int32_t len, uint32_t* code) {
  if (len > 0 && name[0] == '#') {
    uint32_t value = 0;
    int32_t i = 1;

    if (i < len && (name[i] == 'x' || name[i] == 'X')) {
      ++i;
      if (i >= len) return false;
      for (; i < len; ++i) {
        const char c = name[i];
        uint32_t digit = 0;
        if (c >= '0' && c <= '9') {
          digit = static_cast<uint32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
          digit = static_cast<uint32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
          digit = static_cast<uint32_t>(c - 'A' + 10);
        } else {
          return false;
        }
        value = value * 16 + digit;
        if (value > 0x10FFFF) return false;
      }
    } else {
      if (i >= len) return false;
      for (; i < len; ++i) {
        if (name[i] < '0' || name[i] > '9') return false;
        value = value * 10 + static_cast<uint32_t>(name[i] - '0');
        if (value > 0x10FFFF) return false;
      }
    }

    // A control code and the two halves of a surrogate pair are not text: a book that carries one is a book
    // damaged in the making, and this reader says so by leaving the entity as it was written.
    if (value < 32 || (value >= 0xD800 && value <= 0xDFFF)) return false;

    *code = value;
    return true;
  }

  for (unsigned i = 0; i < sizeof(kEntities) / sizeof(kEntities[0]); ++i) {
    const int32_t name_len = static_cast<int32_t>(strlen(kEntities[i].name));
    if (name_len == len && memcmp(kEntities[i].name, name, static_cast<size_t>(len)) == 0) {
      *code = kEntities[i].code;
      return true;
    }
  }

  return false;
}

// **The number of an attribute** (1.1.82): `width="120"`, `width='120px'` and `width="120"` with spaces are the same number, and the
// one that is not a number is zero —a `width="100%"` is a size this reader cannot honour and it is better not to invent it— (docs/46).
int16_t attr_number(const char* raw, int32_t raw_len, const char* name) {
  char value[16];

  if (!attr_value(raw, raw_len, name, value, static_cast<int32_t>(sizeof(value)))) return 0;

  int32_t at = 0;
  while (value[at] == ' ') ++at;

  int32_t number = 0;
  int32_t digits = 0;
  while (value[at] >= '0' && value[at] <= '9' && digits < 4) {
    number = number * 10 + (value[at] - '0');
    ++at;
    ++digits;
  }

  if (digits == 0) return 0;
  // A unit of a hundredth of the screen is not this: `%`, `em` and `pt` are refused, and `px` and nothing are the same.
  if (value[at] != '\0' && value[at] != 'p' && value[at] != 'P' && value[at] != ' ') return 0;

  return static_cast<int16_t>(number > 4095 ? 4095 : number);
}

// **A UTF-8 sequence of the chapter**: how many bytes it takes and the code inside, or 0 when the byte is not
// the start of a well-formed one. The overlong forms, the surrogates and the codes past Unicode are refused
// by the same rules the entity reader applies, because both end in the same place —one code of the face—.
int32_t utf8_at(const char* data, int32_t size, int32_t at, uint32_t* code) {
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(data);
  const uint8_t first = bytes[at];

  if (first < 0x80) {
    *code = first;
    return 1;
  }

  int32_t length = 0;
  uint32_t value = 0;

  if ((first & 0xE0) == 0xC0) {
    length = 2;
    value = first & 0x1Fu;
  } else if ((first & 0xF0) == 0xE0) {
    length = 3;
    value = first & 0x0Fu;
  } else if ((first & 0xF8) == 0xF0) {
    length = 4;
    value = first & 0x07u;
  } else {
    return 0;
  }

  if (at + length > size) return 0;

  for (int32_t i = 1; i < length; ++i) {
    const uint8_t next = bytes[at + i];
    if ((next & 0xC0) != 0x80) return 0;
    value = (value << 6) | (next & 0x3Fu);
  }

  if (length == 2 && value < 0x80) return 0;
  if (length == 3 && value < 0x800) return 0;
  if (length == 4 && value < 0x10000) return 0;
  if (value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return 0;

  *code = value;
  return length;
}

}  // namespace

bool block_is(const Token& token, const char* name) {
  if (token.block == nullptr || name == nullptr) return false;

  const int32_t len = static_cast<int32_t>(strlen(name));

  return token.block_len == len && memcmp(token.block, name, static_cast<size_t>(len)) == 0;
}

Tokens::Tokens(const char* data, int32_t size, int32_t from)
    : data_(data),
      size_(size < 0 ? 0 : size),
      pos_(from),
      tag_at_(0),
      in_tag_(false),
      tag_len_(0),
      skip_(nullptr),
      tail_len_(0),
      word_len_(0),
      word_at_(0),
      word_block_len_(0),
      word_klass_len_(0),
      word_bold_(false),
      word_italic_(false),
      word_rise_(0),
      bold_(0),
      italic_(0),
      sup_(0),
      sub_(0),
      inset_(0),
      block_len_(0),
      have_block_(false),
      klass_len_(0),
      have_klass_(false),
      link_href_len_(0),
      link_at_(0),
      link_pending_(false),
      link_closing_(false),
      links_open_(0),
      pre_(false),
      href_len_(0),
      pic_at_(0),
      pic_after_(0),
      pic_floats_(false),
      pic_right_(false),
      pic_waiting_(false),
      not_utf8_(false),
      want_w_(0),
      want_h_(0),
      break_waiting_(false),
      break_rule_(false),
      break_at_(0),
      mark_head_(0),
      mark_count_(0),
      anchor_head_(0),
      anchor_count_(0) {
  tag_[0] = 0;
  word_[0] = 0;
  word_block_[0] = 0;
  word_klass_[0] = 0;
  block_[0] = 0;
  klass_[0] = 0;
  link_href_[0] = 0;
  href_[0] = 0;
  tail_[0] = 0;

  if (pos_ < 0) pos_ = 0;
  if (pos_ > size_) pos_ = size_;
}

char Tokens::peek() const { return (pos_ < size_) ? data_[pos_] : 0; }

void Tokens::start_word(int32_t at) {
  if (word_len_ > 0) return;

  word_at_ = at;
  word_block_len_ = have_block_ ? block_len_ : 0;
  // **I la classe del bloc** (1.1.82): it is read when the word begins, for the same reason the block is —a tag in the middle
  // of a word belongs to the next one— and the book's stylesheet is asked about it (docs/46, A2).
  word_klass_len_ = have_klass_ ? klass_len_ : 0;

  if (word_block_len_ > 0) memcpy(word_block_, block_, static_cast<size_t>(word_block_len_));
  if (word_klass_len_ > 0) memcpy(word_klass_, klass_, static_cast<size_t>(word_klass_len_));

  // **The ink is read when the word begins**, like the block: a tag that arrives in the middle of a word
  // belongs to the next one.
  word_bold_ = bold_ > 0;
  word_italic_ = italic_ > 0;
  word_rise_ = static_cast<int8_t>(sup_ > 0 ? -1 : (sub_ > 0 ? 1 : 0));
  word_inset_ = inset_ > 0;

  have_block_ = false;
  // **And the class ends with the first word of the block**, like the block: in `p class="x"` the second word belongs to the same
  // paragraph and does not open it again, so it does not carry the class again (docs/46, A2).
  have_klass_ = false;
}

void Tokens::append_byte(char c) {
  if (word_len_ < kMaxWord - 1) word_[word_len_++] = c;
}

// **One code of the text as one byte of the face**: the letters of Latin-1 as they are, the marks it cannot
// carry as the letter that stands for them, and `?` for everything else —which a book of this house never
// carries and a broken one may—.
void Tokens::append_code(uint32_t code) {
  if (code == 0) return;

  // A code of the C1 range is a byte of Windows-1252, and an old book writes its dashes and its apostrophes
  // that way: `&#150;` is a dash and not a question mark (see `kCp1252`).
  if (code >= 0x80 && code <= 0x9F) {
    const uint32_t mapped = kCp1252[code - 0x80];
    if (mapped == 0) {
      append_byte('?');
      return;
    }
    code = mapped;
  }

  for (unsigned i = 0; i < sizeof(kStandIns) / sizeof(kStandIns[0]); ++i) {
    if (kStandIns[i].code != code) continue;
    if (kStandIns[i].byte != 0) append_byte(static_cast<char>(kStandIns[i].byte));
    return;
  }

  if (code < 0x80 || (code >= 0xA0 && code <= 0xFF)) {
    append_byte(static_cast<char>(code));
    return;
  }

  append_byte('?');
}

void Tokens::entity() {
  const int32_t amp_at = pos_ - 1;

  char name[16];
  int32_t n = 0;

  while (n < 12 && pos_ < size_) {
    const char c = data_[pos_];
    if (c == ';' || c == '<' || is_space(c)) break;
    name[n++] = c;
    ++pos_;
  }

  start_word(amp_at);

  const bool closed = (pos_ < size_ && data_[pos_] == ';');

  if (closed) ++pos_;

  uint32_t code = 0;

  if (!entity_code(name, n, &code)) {
    // An entity nobody knows stays as it was written, which is what a reader of an old book wants to see.
    append_byte('&');
    for (int32_t i = 0; i < n; ++i) append_byte(name[i]);
    if (closed) append_byte(';');
    return;
  }

  append_code(code);
}

void Tokens::push_mark(Token::Cell kind, bool header, int32_t at) {
  if (mark_count_ >= kMarkSlots) return;

  Mark& mark = mark_[(mark_head_ + mark_count_) % kMarkSlots];

  mark.kind = kind;
  mark.header = header;
  mark.at = at;

  ++mark_count_;
}

// **An anchor in the queue** (1.1.48): the name is copied because the tag it came from is overwritten by the next one, so
// what waits is the name and not a pointer inside the tag.
void Tokens::push_anchor(const char* name, int32_t at) {
  if (name == nullptr || name[0] == '\0' || anchor_count_ >= kAnchorSlots) return;

  AnchorName& one = anchor_[ (anchor_head_ + anchor_count_) % kAnchorSlots ];

  int32_t n = 0;
  while (n < kMaxAnchor - 1 && name[n] != '\0') {
    one.name[n] = name[n];
    ++n;
  }
  one.name[n] = '\0';
  one.at = at;

  ++anchor_count_;
}

// **A link in the queue** (1.1.82): the href is copied for the same reason the name of an anchor is —the tag it came from is
// overwritten by the next one— and what the page does with it is keep it with the words that fall inside the piece (docs/46, C22).
void Tokens::push_link(const char* href, int32_t at, bool closing) {
  link_at_ = at;
  link_closing_ = closing;
  link_href_len_ = 0;
  link_href_[0] = 0;

  if (!closing && href != nullptr) {
    int32_t n = 0;
    while (n < kMaxHref - 1 && href[n] != '\0') {
      link_href_[n] = href[n];
      ++n;
    }
    link_href_[n] = '\0';
    link_href_len_ = n;
  }

  link_pending_ = true;
}

void Tokens::handle_tag() {
  tag_[tag_len_ < 255 ? tag_len_ : 255] = 0;

  const int32_t tag_len = tag_len_ > 255 ? 255 : tag_len_;

  char low[256];
  lower_copy(tag_, tag_len, low, static_cast<int32_t>(sizeof(low)));

  const char* p = low;
  while (*p == ' ') ++p;

  const bool closing = (*p == '/');
  if (closing) ++p;
  while (*p == ' ') ++p;

  char name[16];
  int32_t n = 0;

  while (n < 15 && (is_alnum(*p) || *p == ':' || *p == '-' || *p == '_')) {
    name[n++] = *p++;
  }
  name[n] = 0;

  // **The name of an anchor** (1.1.48): the `id` of any tag and the `name` of an `<a>`, which is where an index, a footnote and an
  // internal link point. Nothing stops: a `<p id="cap3">` is an anchor **and** the block of a paragraph, so what
  // is done is to note the name and let the tag follow its path (docs/46, docs/70).
  if (!closing) {
    char anchor[kMaxAnchor];
    if (attr_value_whole(tag_, tag_len, "id", anchor, static_cast<int32_t>(sizeof(anchor)))) {
      push_anchor(anchor, tag_at_);
    } else if (strcmp(name, "a") == 0 &&
               attr_value_whole(tag_, tag_len, "name", anchor, static_cast<int32_t>(sizeof(anchor)))) {
      push_anchor(anchor, tag_at_);
    }
  }

  // **A door** (1.1.82, docs/46 C22): an `<a href>` is not a block and not a mark of ink —it is a range of words that a
  // person may press—, so what arrives is where the piece begins and where it ends. An `<a>` without `href` (a `name`) has
  // already stayed as an anchor and opens no door (docs/46, C22).
  if (strcmp(name, "a") == 0) {
    if (closing) {
      if (links_open_ > 0) {
        --links_open_;
        push_link(nullptr, tag_at_, true);
      }
    } else {
      char href[kMaxHref];
      if (attr_value(tag_, tag_len, "href", href, static_cast<int32_t>(sizeof(href)))) {
        ++links_open_;
        push_link(href, tag_at_, false);
      }
    }
  }

  if (!closing && strcmp(name, "script") == 0) {
    skip_ = "script";
    tail_len_ = 0;
    return;
  }
  if (!closing && strcmp(name, "style") == 0) {
    skip_ = "style";
    tail_len_ = 0;
    return;
  }
  if (!closing && strcmp(name, "head") == 0) {
    // The title of the document lives here, and it is not a paragraph.
    skip_ = "head";
    tail_len_ = 0;
    return;
  }

  if (!closing && (strcmp(name, "br") == 0 || strcmp(name, "hr") == 0)) {
    // **A line end and a rule are tokens of their own.** As a pending block they would be lost: two `<br>` in
    // a row are two line ends, and an `<hr>` followed by a `<p>` would be overwritten by the `p`.
    //
    // **And the byte of the jump is its `<`** (0.200.17): `at` is what a page ends at, and a page that ends on a rule
    // says the byte the next page starts at —the byte after the tag is a `<hr>` that is never painted again—.
    break_rule_ = (name[0] == 'h');
    break_at_ = tag_at_;
    break_waiting_ = true;
    return;
  }

  if (strcmp(name, "pre") == 0) {
    // **A `<pre>` is where the line ends are the author's**: inside it a newline is a line of the page and not
    // a space between words. It is the only block whose white space is information, and a poem or a block of
    // code lives or dies by it (the spaces still collapse).
    pre_ = !closing;
  }

  // **The grid of a table**, which the `block` of a word cannot say: two cells one after the other are the
  // same block (`td`), so a page has no way to know where one ends and the next begins. A word that was half
  // read goes before the mark: `next()` looks at the queue after the word in progress, so the last word of a
  // cell is handed on inside its own cell.
  if (strcmp(name, "td") == 0 || strcmp(name, "th") == 0) {
    push_mark(closing ? Token::kCellClose : Token::kCellOpen, strcmp(name, "th") == 0, tag_at_);
  } else if (strcmp(name, "tr") == 0) {
    if (closing) push_mark(Token::kRowClose, false, tag_at_);
  } else if (strcmp(name, "table") == 0) {
    if (closing) push_mark(Token::kTableClose, false, tag_at_);
  }

  // **The marks that live inside a line.** What is kept here is only what the book says; what a page does
  // with it is the page's.
  if (strcmp(name, "b") == 0 || strcmp(name, "strong") == 0) {
    bold_ += closing ? -1 : 1;
    if (bold_ < 0) bold_ = 0;
    return;
  }
  if (strcmp(name, "i") == 0 || strcmp(name, "em") == 0) {
    italic_ += closing ? -1 : 1;
    if (italic_ < 0) italic_ = 0;
    return;
  }
  if (strcmp(name, "sup") == 0) {
    sup_ += closing ? -1 : 1;
    if (sup_ < 0) sup_ = 0;
    return;
  }
  if (strcmp(name, "sub") == 0) {
    sub_ += closing ? -1 : 1;
    if (sub_ < 0) sub_ = 0;
    return;
  }

  if (!closing && (strcmp(name, "img") == 0 || strcmp(name, "image") == 0)) {
    picture_from_tag(tag_, tag_len);
    return;
  }

  // **The blocks a page insets, counted and not flagged** (0.130.0): a quotation holds paragraphs, and the
  // paragraph inside one is a `p` like any other, so the block that opened the word says nothing about the
  // inset. A count, because a book nests a figure in a quotation and a quotation in a definition.
  if (strcmp(name, "blockquote") == 0 || strcmp(name, "figure") == 0 || strcmp(name, "dd") == 0) {
    inset_ += closing ? -1 : 1;
    if (inset_ < 0) inset_ = 0;
  }

  if (is_block_tag(name)) {
    memcpy(block_, name, static_cast<size_t>(n) + 1);
    block_len_ = n;
    have_block_ = true;
    // **The class of the block, read with it** (1.1.82): the `class` is what the small stylesheet of a book selects on, and the
    // that does not have one is left with an empty class and not with the one of the element before (docs/46, A2).
    have_klass_ = false;
    klass_len_ = 0;
    if (!closing) {
      char value[sizeof(klass_)];
      if (attr_value_whole(tag_, tag_len, "class", value, static_cast<int32_t>(sizeof(value)))) {
        int32_t k = 0;
        while (k < static_cast<int32_t>(sizeof(klass_)) - 1 && value[k] != '\0') {
          klass_[k] = value[k];
          ++k;
        }
        klass_[k] = '\0';
        klass_len_ = k;
        have_klass_ = k > 0;
      }
    }
  }
}

void Tokens::picture_from_tag(const char* raw, int32_t raw_len) {
  char href[kMaxHref];

  if (!attr_value(raw, raw_len, "src", href, static_cast<int32_t>(sizeof(href))) &&
      !attr_value(raw, raw_len, "href", href, static_cast<int32_t>(sizeof(href)))) {
    // An `<img>` with no source is not a picture: nothing is painted and nothing is said.
    return;
  }

  // **The size the book asks for** (1.1.82): `width`/`height` in pixels, which is what a chapter mark uses to be a mark and
  // not half a page. Zero when the book does not say it, and then the file rules, which is what there was (docs/46, A3).
  want_w_ = attr_number(raw, raw_len, "width");
  want_h_ = attr_number(raw, raw_len, "height");

  int32_t len = static_cast<int32_t>(strlen(href));

  for (int32_t i = 0; i < len; ++i) {
    if (href[i] == '#') {
      len = i;
      break;
    }
  }

  if (len <= 0) return;

  // **The side**: `float:left` in the style, `align="left"` of EPUB 2, or a class with `float` in its name
  // —which is the only hint there is while the CSS of the book is ignored—.
  bool right = false;
  bool side = false;

  char value[64];

  if (attr_value(raw, raw_len, "style", value, static_cast<int32_t>(sizeof(value)))) {
    side = style_floats(value, &right);
  }

  if (!side && attr_value(raw, raw_len, "align", value, static_cast<int32_t>(sizeof(value)))) {
    char low[16];
    lower_copy(value, static_cast<int32_t>(strlen(value)), low, static_cast<int32_t>(sizeof(low)));

    if (strcmp(low, "left") == 0) {
      side = true;
      right = false;
    } else if (strcmp(low, "right") == 0) {
      side = true;
      right = true;
    }
  }

  if (!side && attr_value(raw, raw_len, "class", value, static_cast<int32_t>(sizeof(value)))) {
    char low[64];
    lower_copy(value, static_cast<int32_t>(strlen(value)), low, static_cast<int32_t>(sizeof(low)));

    if (strstr(low, "float") != nullptr) {
      if (strstr(low, "left") != nullptr) {
        side = true;
        right = false;
      } else if (strstr(low, "right") != nullptr) {
        side = true;
        right = true;
      }
    }
  }

  for (int32_t i = 0; i < len && i < kMaxHref - 1; ++i) href_[i] = href[i];

  href_len_ = len < kMaxHref - 1 ? len : kMaxHref - 1;
  pic_at_ = tag_at_;
  pic_after_ = pos_;
  pic_floats_ = side;
  pic_right_ = right;
  pic_waiting_ = true;
}

bool Tokens::take_word(Token& out) {
  if (word_len_ == 0) return false;

  out = Token();
  out.kind = Token::kWord;
  out.text = word_;
  out.text_len = word_len_;
  out.block = word_block_len_ > 0 ? word_block_ : nullptr;
  out.block_len = word_block_len_;
  out.klass = word_klass_len_ > 0 ? word_klass_ : nullptr;
  out.klass_len = word_klass_len_;
  out.at = word_at_;
  out.href = nullptr;
  out.href_len = 0;
  out.after = 0;
  out.floats = false;
  out.right_side = false;
  out.rule = false;
  out.bold = word_bold_;
  out.italic = word_italic_;
  out.rise = word_rise_;
  out.inset = word_inset_;

  word_len_ = 0;
  word_block_len_ = 0;
  word_klass_len_ = 0;

  return true;
}

bool Tokens::next(Token& out) {
  for (;;) {
    // A word that is half read goes first: the picture, the `<br>` or the `<hr>` that interrupted it come in
    // the next call.
    if (word_len_ > 0 &&
        (pic_waiting_ || break_waiting_ || link_pending_ || mark_count_ > 0 || anchor_count_ > 0)) {
      return take_word(out);
    }

    // **The marks of a table come before a picture**: `</td><img>` inside a table is a cell that ends and
    // then a picture, and the other way round it would paint the picture in the wrong column.
    if (mark_count_ > 0) {
      const Mark& mark = mark_[mark_head_];

      out = Token();
      out.kind = Token::kCell;
      out.at = mark.at;
      out.after = mark.at;
      out.cell = mark.kind;
      out.header = mark.header;

      mark_head_ = (mark_head_ + 1) % kMarkSlots;
      --mark_count_;

      return true;
    }

    // **And the anchors**, which are the name of a place and the byte where it is (1.1.48): behind the marks of the table, because a
    // `<td id="x">` is the cell that opens and the name of the place at the same time and what arrives first is what the page needs to
    // col·locar la fila (docs/46).
    if (anchor_count_ > 0) {
      const AnchorName& one = anchor_[anchor_head_];

      out = Token();
      out.kind = Token::kAnchor;
      out.at = one.at;
      out.after = one.at;
      out.text = one.name;
      out.text_len = static_cast<int32_t>(strlen(one.name));

      anchor_head_ = (anchor_head_ + 1) % kAnchorSlots;
      --anchor_count_;

      return true;
    }

    // **And the door** (1.1.82): the link comes after the anchors —a `<a id="x" href="y">` is both things and the name has to
    // arrive before the words it names— and before the image, because an `<a href><img></a>` is a photo that is a door and what
    // the page must see first is where the piece opens (docs/46, C22).
    if (link_pending_) {
      link_pending_ = false;

      out = Token();
      out.kind = Token::kLink;
      out.at = link_at_;
      out.after = link_at_;
      out.closing = link_closing_;
      out.href = link_closing_ ? nullptr : link_href_;
      out.href_len = link_href_len_;

      return true;
    }

    if (pic_waiting_) {
      pic_waiting_ = false;

      out = Token();
      out.kind = Token::kPicture;
      out.at = pic_at_;
      out.after = pic_after_;
      out.href = href_;
      out.href_len = href_len_;
      out.floats = pic_floats_;
      out.right_side = pic_right_;
      out.want_w = want_w_;
      out.want_h = want_h_;

      return true;
    }

    if (break_waiting_) {
      break_waiting_ = false;

      out = Token();
      out.kind = Token::kBreak;
      out.at = break_at_;
      out.after = pos_;
      out.rule = break_rule_;

      return true;
    }

    if (pos_ >= size_) {
      if (word_len_ > 0) return take_word(out);
      return false;
    }

    const char c = data_[pos_++];

    if (skip_ != nullptr) {
      if (strcmp(skip_, "comment") == 0) {
        if (c == '-' && peek() == '-') {
          ++pos_;
          if (peek() == '>') ++pos_;
          skip_ = nullptr;
        }
        continue;
      }

      // **The end of the block that is being skipped**: `</script`, `</style` or `</head`. The tail keeps the
      // last characters seen, and eight are enough for the longest name of the three.
      if (tail_len_ < static_cast<int32_t>(sizeof(tail_)) - 1) tail_[tail_len_++] = lower_char(c);
      tail_[tail_len_] = 0;

      char probe[16];
      probe[0] = '<';
      probe[1] = '/';
      int32_t probe_len = 2;
      for (const char* name = skip_; *name != 0 && probe_len < 15; ++name) probe[probe_len++] = *name;
      probe[probe_len] = 0;

      if (strstr(tail_, probe) != nullptr) {
        char d = peek();
        while (d != 0 && d != '>') {
          ++pos_;
          d = peek();
        }
        if (d == '>') ++pos_;
        skip_ = nullptr;
        tail_len_ = 0;
      } else if (tail_len_ > 8) {
        memmove(tail_, tail_ + (tail_len_ - 8), 8);
        tail_len_ = 8;
        tail_[tail_len_] = 0;
      }
      continue;
    }

    if (in_tag_) {
      if (c == '>') {
        in_tag_ = false;
        handle_tag();
        continue;
      }
      if (tag_len_ < static_cast<int32_t>(sizeof(tag_)) - 1) tag_[tag_len_++] = c;
      continue;
    }

    if (c == '<') {
      tag_at_ = pos_ - 1;

      if (peek() == '!') {
        ++pos_;
        if (peek() == '-') {
          ++pos_;
          if (peek() == '-') {
            ++pos_;
            skip_ = "comment";
            tail_len_ = 0;
          } else {
            in_tag_ = true;
            tag_len_ = 0;
          }
        } else {
          in_tag_ = true;
          tag_len_ = 0;
        }
      } else {
        in_tag_ = true;
        tag_len_ = 0;
      }

      if (word_len_ > 0) return take_word(out);
      continue;
    }

    if (c == '&') {
      entity();
      continue;
    }

    if (is_space(c)) {
      // A `<pre>` is a poem or a table of lines, and its newlines are line ends; everywhere else a newline is
      // just a space.
      if (c == '\n' && pre_) {
        break_rule_ = false;
        break_at_ = pos_ - 1;  // the newline itself, which is the byte a page that ends here goes back to
        break_waiting_ = true;
        continue;
      }

      if (word_len_ > 0) return take_word(out);
      continue;
    }

    // **A byte of a word, and the one place where the text of the book becomes a byte of the face.** A byte
    // above ASCII opens a UTF-8 sequence and takes as many bytes as it says; a byte that is not one is a
    // chapter already written in Latin-1 (some are, mislabelled), and a byte of Latin-1 is a code of the face
    // as it is.
    start_word(pos_ - 1);

    if (static_cast<uint8_t>(c) < 0x80) {
      append_byte(c);
      continue;
    }

    uint32_t code = 0;
    const int32_t used = utf8_at(data_, size_, pos_ - 1, &code);

    if (used == 0) {
      // **A byte that is not UTF-8 is a book labelled one way and written another**: it goes in as Latin-1, which is
      // what it is, and the chapter stays marked so the reader can say it instead of keeping quiet (docs/46, A2).
      not_utf8_ = true;
      append_byte(c);
      continue;
    }

    append_code(code);
    pos_ = pos_ - 1 + used;
  }
}

// ------------------------------------------------------------------ the book's stylesheet

namespace {

bool same_text(const char* a, int32_t a_len, const char* b, int32_t b_len) {
  if (a_len != b_len) return false;
  for (int32_t i = 0; i < a_len; ++i) {
    if (lower_char(a[i]) != lower_char(b[i])) return false;
  }
  return true;
}

int32_t trimmed_from(const char* text, int32_t len, int32_t at) {
  while (at < len && (text[at] == ' ' || text[at] == '\t' || text[at] == '\n' || text[at] == '\r')) ++at;
  return at;
}

int32_t trimmed_to(const char* text, int32_t at) {
  while (at > 0 && (text[at - 1] == ' ' || text[at - 1] == '\t' || text[at - 1] == '\n' || text[at - 1] == '\r')) --at;
  return at;
}

// **A length of a stylesheet**: `0`, `1.2em`, `12px`, `1em`, `150%`. What this system can honour is the em —a line of
// the body is the em of a book— and the pixel; `pt`, `cm` and `mm` are the size of the paper of a printer and are taken as
// pixels with the first number, which is closer than throwing the line away (docs/46, C23).
Length read_a_length(const char* text, int32_t len) {
  Length out;
  int32_t at = trimmed_from(text, len, 0);
  const int32_t end = trimmed_to(text, len);

  int32_t whole = 0;
  int32_t digits = 0;
  while (at < end && text[at] >= '0' && text[at] <= '9' && digits < 4) {
    whole = whole * 10 + (text[at] - '0');
    ++at;
    ++digits;
  }
  int32_t fraction = 0;
  int32_t places = 0;
  if (at < end && (text[at] == '.' || text[at] == ',')) {
    ++at;
    while (at < end && text[at] >= '0' && text[at] <= '9' && places < 2) {
      fraction = fraction * 10 + (text[at] - '0');
      ++at;
      ++places;
    }
  }
  if (digits == 0 && places == 0) return out;

  int32_t hundredths = whole * 100 + ((places == 0) ? 0 : (places == 1 ? fraction * 10 : fraction));

  // **The unit, and not its letter** (1.1.82, found on the glass): `mm` ended up as one pixel —the letter `m` counted for
  // `px`, `pt`, `cm`, `mm` and `in` at the same time— and a six-millimetre indent was painted six pixels, so it could not be seen.
  // What counts is the kind of measure: `px` is one pixel, millimetres and centimetres are the paper of this glass —the
  // value in hundredths of a millimetre, and the paginator is the one that turns them back into pixels— and `%`, `em` or nothing is a part of the body of the
  // lletra (docs/46, C23).
  int32_t scaled = hundredths > 2000 ? 2000 : hundredths;
  out.unit = 1;
  if (at < end) {
    const char unit = lower_char(text[at]);
    if (unit == 'p' && (at + 1) < end && lower_char(text[at + 1]) == 'x') {
      out.unit = 2;
    } else if (unit == 'm') {
      out.unit = 3;
    } else if (unit == 'c' && (at + 1) < end && lower_char(text[at + 1]) == 'm') {
      out.unit = 3;
      scaled = (scaled > 200) ? 2000 : scaled * 10;
    }
  }
  out.value = static_cast<int16_t>(scaled);

  return out;
}

// **A declaration of the sheet**: the name, lowercased and without spaces, and the value as it was written.
bool split_declaration(const char* text, int32_t at, int32_t end, int32_t& name_from, int32_t& name_to,
                       int32_t& value_from, int32_t& value_to) {
  int32_t colon = -1;
  for (int32_t i = at; i < end; ++i) {
    if (text[i] == ':') {
      colon = i;
      break;
    }
  }
  if (colon < 0) return false;

  name_from = trimmed_from(text, end, at);
  name_to = trimmed_to(text, colon);
  value_from = trimmed_from(text, end, colon + 1);
  value_to = trimmed_to(text, end);

  return name_to > name_from && value_to > value_from;
}

// **The piece of the selector that rules**: the last of a group (`h1, h2 { }`) and the last of a descent (`div p { }`), which is the
// element the words of a paragraph are inside. What is left is a tag, a class or the two (docs/46, C23).
void the_selector(const char* text, int32_t len, char* out, int32_t cap) {
  int32_t at = trimmed_from(text, len, 0);
  int32_t end = trimmed_to(text, len);

  // the last of a group
  for (int32_t i = end; i > at; --i) {
    if (text[i - 1] == ',') {
      at = trimmed_from(text, end, i);
      break;
    }
  }
  // the last of a descent
  for (int32_t i = end; i > at; --i) {
    if (text[i - 1] == ' ' || text[i - 1] == '>' || text[i - 1] == '+') {
      at = trimmed_from(text, end, i);
      break;
    }
  }
  // a state or a pseudo element (`p:first-line`, `p::before`) is not a block this page paints
  for (int32_t i = at; i < end; ++i) {
    if (text[i] == ':') {
      end = i;
      break;
    }
  }

  int32_t n = 0;
  while (at < end && n < cap - 1) out[n++] = text[at++];
  out[n] = 0;
}

}  // namespace

uint8_t read_css(const char* data, int32_t size, Rule* rules, uint8_t cap) {
  if (data == nullptr || size <= 0 || rules == nullptr || cap == 0) return 0;

  uint8_t count = 0;
  int32_t at = 0;

  while (at < size && count < cap) {
    // **Where the sheet begins**: `<style` and then the `>` that closes the tag, and what is there until the `</style>` is the text.
    int32_t open = -1;
    for (int32_t i = at; i + 6 <= size; ++i) {
      if (data[i] != '<') continue;
      if (lower_char(data[i + 1]) != 's' || lower_char(data[i + 2]) != 't' || lower_char(data[i + 3]) != 'y' ||
          lower_char(data[i + 4]) != 'l' || lower_char(data[i + 5]) != 'e') {
        continue;
      }
      open = i;
      break;
    }
    if (open < 0) break;

    int32_t from = open;
    while (from < size && data[from] != '>') ++from;
    if (from >= size) break;
    ++from;

    int32_t to = from;
    while (to + 8 <= size) {
      if (data[to] == '<' && lower_char(data[to + 1]) == '/' && lower_char(data[to + 2]) == 's' &&
          lower_char(data[to + 3]) == 't' && lower_char(data[to + 4]) == 'y' && lower_char(data[to + 5]) == 'l' &&
          lower_char(data[to + 6]) == 'e') {
        break;
      }
      ++to;
    }
    if (to + 8 > size) to = size;

    // **The rules of the sheet**: `selector { a: b; c: d }`, and what is not that —an `@media`, a comment— is skipped whole.
    int32_t i = from;
    while (i < to && count < cap) {
      int32_t brace = -1;
      for (int32_t k = i; k < to; ++k) {
        if (data[k] == '{') {
          brace = k;
          break;
        }
        if (data[k] == '}') i = k + 1;
      }
      if (brace < 0) break;

      int32_t close = -1;
      for (int32_t k = brace + 1; k < to; ++k) {
        if (data[k] == '}') {
          close = k;
          break;
        }
      }
      if (close < 0) break;

      Rule rule;
      the_selector(data + i, brace - i, rule.selector, static_cast<int32_t>(sizeof(rule.selector)));
      i = close + 1;

      if (rule.selector[0] == '\0') continue;

      int32_t d = brace + 1;
      while (d < close) {
        int32_t semi = close;
        for (int32_t k = d; k < close; ++k) {
          if (data[k] == ';') {
            semi = k;
            break;
          }
        }

        int32_t name_from = 0;
        int32_t name_to = 0;
        int32_t value_from = 0;
        int32_t value_to = 0;
        if (split_declaration(data, d, semi, name_from, name_to, value_from, value_to)) {
          const char* name = data + name_from;
          const int32_t name_len = name_to - name_from;
          const char* value = data + value_from;
          const int32_t value_len = value_to - value_from;

          if (same_text(name, name_len, "text-align", 10)) {
            if (same_text(value, value_len, "center", 6) || same_text(value, value_len, "centre", 6)) {
              rule.align = 2;
            } else if (same_text(value, value_len, "right", 5) || same_text(value, value_len, "end", 3)) {
              rule.align = 3;
            } else if (same_text(value, value_len, "justify", 7)) {
              // **A full line is justified to both margins** (1.1.82, docs/46 C23), which is what a book asks for with
              // `p { text-align: justify }` and what makes a paragraph look like a paragraph (docs/46, C23).
              rule.align = 4;
            } else {
              rule.align = 1;
            }
          } else if (same_text(name, name_len, "text-indent", 11)) {
            rule.indent = read_a_length(value, value_len);
          } else if (same_text(name, name_len, "margin-top", 10)) {
            rule.before = read_a_length(value, value_len);
          } else if (same_text(name, name_len, "margin-bottom", 13)) {
            rule.after = read_a_length(value, value_len);
          } else if (same_text(name, name_len, "margin", 6)) {
            // **`margin: a b c`**: the first number is the air above and the last the air below, which is what a book writes
            // when it writes three or four of them (docs/46, C23).
            int32_t first_end = value_from;
            while (first_end < value_to && data[first_end] != ' ') ++first_end;
            rule.before = read_a_length(data + value_from, first_end - value_from);
            int32_t last_from = value_to;
            while (last_from > value_from && data[last_from - 1] != ' ') --last_from;
            rule.after = read_a_length(data + last_from, value_to - last_from);
          } else if (same_text(name, name_len, "font-style", 10)) {
            if (value_len >= 6 && lower_char(value[0]) == 'i') rule.ink = static_cast<uint8_t>(rule.ink | 2u);
          } else if (same_text(name, name_len, "font-weight", 11)) {
            if (same_text(value, value_len, "bold", 4) || value_len >= 3) {
              if (value[0] == 'b' || value[0] == '7' || value[0] == '8' || value[0] == '9') {
                rule.ink = static_cast<uint8_t>(rule.ink | 1u);
              }
            }
          }
        }

        d = semi + 1;
      }

      // **A rule with nothing of ours takes no slot**: a book has two hundred rules and six of them speak of what this
      // page can do, so the one that says nothing is discarded and does not spend one of the twenty-four (docs/46, C23).
      if (rule.align == 0 && rule.indent.unit == 0 && rule.before.unit == 0 && rule.after.unit == 0 && rule.ink == 0) {
        continue;
      }
      rules[count++] = rule;
    }

    at = to + 8;
  }

  return count;
}

const Rule* rule_for(const Css& css, const char* tag, int32_t tag_len, const char* klass, int32_t klass_len) {
  if (css.rules == nullptr || css.count == 0) return nullptr;
  if (tag == nullptr) tag_len = 0;
  if (klass == nullptr) klass_len = 0;

  const Rule* found = nullptr;
  // **The one that most resembles the element rules** (1.1.82): a stylesheet is a cascade and not a list, so `p.para` beats
  // `p` even if it comes before —a class is worth ten and a tag one, which is the count a browser makes— and on a tie the one
  // that arrives later rules (docs/46, C23).
  int32_t best = -1;
  for (uint8_t i = 0; i < css.count; ++i) {
    const Rule& rule = css.rules[i];
    const int32_t len = static_cast<int32_t>(strlen(rule.selector));
    if (len == 0) continue;

    int32_t dot = -1;
    for (int32_t k = 0; k < len; ++k) {
      if (rule.selector[k] == '.') {
        dot = k;
        break;
      }
    }

    const int32_t tag_part = (dot < 0) ? len : dot;
    const int32_t class_from = (dot < 0) ? len : dot + 1;

    // `*` is every element, and a selector that is neither a tag nor a class is not one this page knows.
    int32_t weight = (class_from < len) ? 10 : 0;
    if (tag_part > 0 && !(tag_part == 1 && rule.selector[0] == '*')) {
      if (!same_text(rule.selector, tag_part, tag, tag_len)) continue;
      weight += 1;
    }
    if (class_from < len) {
      // A class of the book may be a list (`class="para first"`): the selector matches if any of them is the one it names.
      bool any = false;
      int32_t at = 0;
      while (at < klass_len && !any) {
        int32_t end = at;
        while (end < klass_len && klass[end] != ' ') ++end;
        any = same_text(rule.selector + class_from, len - class_from, klass + at, end - at);
        at = end + 1;
      }
      if (!any) continue;
    }

    if (weight < best) continue;
    best = weight;
    found = &rule;
  }

  return found;
}

// **The bytes that are no letter** (1.1.82): in valid UTF-8 there is no control byte and no C1, and in Latin-1 the range
// 0x80..0x9F is control, so what counts is the real controls —a line break and a tab are
// text—, the `0x7F` and the five bytes that Windows-1252 does not define (docs/46, C23).
static bool never_a_letter(uint8_t byte) {
  if (byte == 0x7F || byte == 0x81 || byte == 0x8D || byte == 0x8F || byte == 0x90 || byte == 0x9D) return true;
  if (byte < 0x20) return byte != '\n' && byte != '\r' && byte != '\t';
  return false;
}

bool looks_like_junk(const char* data, int32_t size) {
  if (data == nullptr || size <= 0) return false;

  int32_t odd = 0;
  const int32_t step = (size > 4096) ? (size / 4096) : 1;
  int32_t seen = 0;
  for (int32_t i = 0; i < size; i += step) {
    ++seen;
    if (never_a_letter(static_cast<uint8_t>(data[i]))) ++odd;
  }

  // **1 % is enough**: a binary is half zeros and a UTF-16 file is half zeros too, so the threshold must not go
  // tight —a page with a rare byte is not a page of rubbish— (docs/46, C23).
  return (odd * 100) > seen;
}

}  // namespace epub
