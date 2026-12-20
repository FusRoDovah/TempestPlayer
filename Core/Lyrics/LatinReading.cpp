#include "Lyrics/LatinReading.h"

#include <QHash>
#include <QList>

#include <algorithm>
#include <array>

namespace tempest {
namespace {

// --- Korean ---

// The numbers of some letters, as Unicode counts them.
enum Initial { G = 0, N = 2, D = 3, R = 5, M = 6, B = 7, S = 9, SS = 10, None = 11, J = 12, CH = 14, K = 15, T = 16, P = 17, H = 18,
               L = 19 /* Not in Unicode: an R after another one. */ };
enum Final { Open = 0, FinalG = 1, FinalN = 4, FinalL = 8, FinalB = 17, FinalNg = 21 };

constexpr std::array kInitials{"g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h", "l"};
constexpr std::array kVowels{"a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae",
                             "oe", "yo", "u", "wo", "we", "wi", "yu", "eu", "ui", "i"};
constexpr int kVowelI = 20;
constexpr std::array kFinals{"",  "k", "k", "k", "n", "n", "n", "t", "l", "k", "m", "l", "l",  "l",
                             "p", "l", "m", "p", "p", "t", "t", "ng", "t", "t", "k", "t", "p", "t"};

struct Syllable {
    int initial;
    int vowel;
    int final;
};

struct Split {
    int final;
    int initial;
};

/// What stays and what moves on if a vowel follows.
constexpr std::array<Split, 28> kBeforeVowel{{
    {Open, None}, {Open, G}, {Open, 1}, {FinalG, S}, {Open, N}, {FinalN, J}, {Open, N}, {Open, D}, {Open, R}, {FinalL, G},
    {FinalL, M}, {FinalL, B}, {FinalL, S}, {FinalL, T}, {FinalL, P}, {Open, R}, {Open, M}, {Open, B}, {FinalB, S}, {Open, S},
    {Open, SS}, {FinalNg, None}, {Open, J}, {Open, CH}, {Open, K}, {Open, T}, {Open, P}, {Open, None},
}};

/// Changes the sounds where two syllables meet.
void join(Syllable &a, Syllable &b)
{
    const int final = a.final;
    if (b.initial == None) {
        const Split split = kBeforeVowel[final];
        a.final = split.final;
        b.initial = split.initial;
        if (b.vowel == kVowelI && final == 7)
            b.initial = J;
        else if (b.vowel == kVowelI && (final == 25 || final == 13))
            b.initial = CH;
        return;
    }
    if (b.initial == H) {
        switch (final) {
        case 1: case 2: case 24: a.final = Open; b.initial = K; return;
        case 9: a.final = FinalL; b.initial = K; return;
        case 7: case 25: a.final = Open; b.initial = b.vowel == kVowelI ? CH : T; return;
        case 19: case 20: a.final = Open; b.initial = T; return;
        case 17: case 26: a.final = Open; b.initial = P; return;
        case 11: a.final = FinalL; b.initial = P; return;
        case 22: case 23: a.final = Open; b.initial = CH; return;
        case 5: a.final = FinalN; b.initial = CH; return;
        default: break;
        }
    }
    if (final == 27 || final == 6 || final == 15) {
        a.final = final == 27 ? Open : final == 6 ? FinalN : FinalL;
        if (b.initial == G) b.initial = K;
        else if (b.initial == D) b.initial = T;
        else if (b.initial == J) b.initial = CH;
        else if (b.initial == N && final == 27) a.final = FinalN;
        else if (b.initial == H) return;
    }

    const QLatin1StringView sound(kFinals[a.final]);
    if (b.initial == R) {
        if (sound == "n" || sound == "l") {
            a.final = FinalL;
            b.initial = L;
            return;
        }
        if (a.final != Open)
            b.initial = N;
    } else if (b.initial == N && sound == "l") {
        b.initial = L;
        return;
    }
    if (b.initial == N || b.initial == M) {
        if (sound == "k") a.final = FinalNg;
        else if (sound == "t") a.final = FinalN;
        else if (sound == "p") a.final = 16;
    }
}

constexpr char16_t kFirstSyllable = 0xAC00;
constexpr char16_t kLastSyllable = 0xD7A3;

bool isSyllable(QChar c)
{
    return c.unicode() >= kFirstSyllable && c.unicode() <= kLastSyllable;
}

QString korean(QStringView word)
{
    QList<Syllable> syllables;
    for (const QChar c : word) {
        const int number = c.unicode() - kFirstSyllable;
        syllables.append({number / 588, number % 588 / 28, number % 28});
    }
    for (qsizetype i = 0; i + 1 < syllables.size(); ++i)
        join(syllables[i], syllables[i + 1]);
    QString result;
    for (const Syllable &syllable : std::as_const(syllables))
        result += QLatin1StringView(kInitials[syllable.initial]) + QLatin1StringView(kVowels[syllable.vowel])
            + QLatin1StringView(kFinals[syllable.final]);
    return result;
}

// --- Japanese ---

const QHash<QString, QString> &kanaSounds()
{
    static const QHash<QString, QString> sounds = [] {
        QHash<QString, QString> result;
        const auto add = [&](const QString &kana, const char *latin) {
            const QStringList readings = QString::fromLatin1(latin).split(u' ');
            for (qsizetype i = 0; i < kana.size(); ++i)
                result.insert(kana.sliced(i, 1), readings.at(i));
        };
        add(QStringLiteral("あいうえおぁぃぅぇぉ"), "a i u e o a i u e o");
        add(QStringLiteral("かきくけこがぎぐげご"), "ka ki ku ke ko ga gi gu ge go");
        add(QStringLiteral("さしすせそざじずぜぞ"), "sa shi su se so za ji zu ze zo");
        add(QStringLiteral("たちつてとだぢづでど"), "ta chi tsu te to da ji zu de do");
        add(QStringLiteral("なにぬねのまみむめも"), "na ni nu ne no ma mi mu me mo");
        add(QStringLiteral("はひふへほばびぶべぼぱぴぷぺぽ"), "ha hi fu he ho ba bi bu be bo pa pi pu pe po");
        add(QStringLiteral("やゆよゃゅょらりるれろ"), "ya yu yo ya yu yo ra ri ru re ro");
        add(QStringLiteral("わゎゐゑをんゔゕゖ"), "wa wa i e o n vu ka ke");
        // Two characters for one sound.
        const auto addRow = [&](const QString &firsts, const QString &seconds, const char *latin) {
            const QStringList readings = QString::fromLatin1(latin).split(u' ');
            qsizetype i = 0;
            for (const QChar first : firsts) {
                for (const QChar second : seconds)
                    result.insert(QString(first) + second, readings.at(i++));
            }
        };
        const QString y = QStringLiteral("ゃゅょ");
        addRow(QStringLiteral("きぎにひびぴみり"), y,
               "kya kyu kyo gya gyu gyo nya nyu nyo hya hyu hyo bya byu byo pya pyu pyo mya myu myo rya ryu ryo");
        addRow(QStringLiteral("しじちぢ"), y, "sha shu sho ja ju jo cha chu cho ja ju jo");
        addRow(QStringLiteral("しじち"), QStringLiteral("ぇ"), "she je che");
        addRow(QStringLiteral("ふゔ"), QStringLiteral("ぁぃぇぉ"), "fa fi fe fo va vi ve vo");
        addRow(QStringLiteral("う"), QStringLiteral("ぃぇぉ"), "wi we wo");
        addRow(QStringLiteral("てで"), QStringLiteral("ぃゅ"), "ti tyu di dyu");
        addRow(QStringLiteral("とど"), QStringLiteral("ぅ"), "tu du");
        addRow(QStringLiteral("つ"), QStringLiteral("ぁぃぇぉ"), "tsa tsi tse tso");
        addRow(QStringLiteral("い"), QStringLiteral("ぇ"), "ye");
        return result;
    }();
    return sounds;
}

/// Hiragana and katakana, without signs such as the middle dot.
bool isKana(QChar c)
{
    const char16_t u = c.unicode();
    return (u >= 0x3041 && u <= 0x3096) || (u >= 0x30A1 && u <= 0x30F6);
}

constexpr QChar kLongVowel(0x30FC);

bool isVowel(QChar c)
{
    return QStringLiteral("aiueo").contains(c);
}

QString japanese(QStringView word)
{
    QString kana;
    for (const QChar c : word)
        kana += c.unicode() >= 0x30A1 && c.unicode() <= 0x30F6 ? QChar(c.unicode() - 0x60) : c;
    // As words of their own these are particles, which sound different.
    if (kana == u"は")
        return QStringLiteral("wa");
    if (kana == u"へ")
        return QStringLiteral("e");

    const QHash<QString, QString> &sounds = kanaSounds();
    QString result;
    bool isDoubled = false;
    bool isAfterN = false;
    for (qsizetype i = 0; i < kana.size(); ++i) {
        const QChar c = kana.at(i);
        if (c == u'っ') {
            isDoubled = true;
            continue;
        }
        if (c == kLongVowel) {
            if (!result.isEmpty() && isVowel(result.back()))
                result += QChar(result.back());
            continue;
        }
        QString sound = sounds.value(kana.sliced(i, std::min<qsizetype>(2, kana.size() - i)));
        if (!sound.isEmpty() && i + 1 < kana.size())
            ++i;
        else
            sound = sounds.value(QString(c));
        if (isDoubled && !sound.isEmpty() && !isVowel(sound.front()))
            result += sound.startsWith(u"ch") ? QChar(u't') : sound.front();
        if (isAfterN && !sound.isEmpty() && (isVowel(sound.front()) || sound.front() == u'y'))
            result += u'\'';
        result += sound;
        isDoubled = false;
        isAfterN = c == u'ん';
    }
    return result;
}

} // namespace

QString latinReading(const QString &line)
{
    const QString text = line.normalized(QString::NormalizationForm_KC);
    QString result;
    bool isConverted = false;
    for (qsizetype i = 0; i < text.size();) {
        const QChar c = text.at(i);
        if (c.script() == QChar::Script_Han || c.isSurrogate())
            return {};
        qsizetype end = i + 1;
        const auto extend = [&](auto belongs) {
            while (end < text.size() && belongs(text.at(end)))
                ++end;
            return QStringView(text).sliced(i, end - i);
        };
        QString word;
        if (isSyllable(c))
            word = korean(extend(isSyllable));
        else if (isKana(c))
            word = japanese(extend([](QChar next) { return isKana(next) || next == kLongVowel; }));
        if (!word.isEmpty()) {
            // Letters of two scripts that meet are two words.
            if (!result.isEmpty() && result.back().isLetterOrNumber())
                result += u' ';
            result += word;
            isConverted = true;
            if (end < text.size() && text.at(end).isLetterOrNumber())
                result += u' ';
        } else if (c == u'、') {
            result += QStringLiteral(", ");
        } else if (c == u'。') {
            result += QStringLiteral(". ");
        } else if (c == u'・') {
            result += u' ';
        } else {
            result += c;
        }
        i = end;
    }
    return isConverted ? result.simplified() : QString();
}

} // namespace tempest
