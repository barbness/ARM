#include "audioqualityvalidator.h"

#include <cmath>
#include <cstring>

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QtEndian>

namespace {

struct WavInfo {
    bool valid = false;
    QString error;

    quint16 audioFormat = 0;
    quint16 channels = 0;
    quint32 sampleRate = 0;
    quint32 byteRate = 0;
    quint16 blockAlign = 0;
    quint16 bitsPerSample = 0;

    int dataOffset = -1;
    int dataSize = 0;
};

quint16 readLe16(const QByteArray& data, int offset)
{
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

quint32 readLe32(const QByteArray& data, int offset)
{
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

qint16 readS16(const QByteArray& data, int offset)
{
    return qFromLittleEndian<qint16>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

qint32 readS32(const QByteArray& data, int offset)
{
    return qFromLittleEndian<qint32>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

double clampDouble(double value, double minValue, double maxValue)
{
    if (value < minValue) {
        return minValue;
    }

    if (value > maxValue) {
        return maxValue;
    }

    return value;
}

WavInfo parseWav(const QByteArray& data)
{
    WavInfo info;

    if (data.size() < 44) {
        info.error = "Файл слишком маленький для WAV.";
        return info;
    }

    if (QByteArray(data.constData(), 4) != "RIFF" || QByteArray(data.constData() + 8, 4) != "WAVE") {
        info.error = "Файл не является WAV/RIFF.";
        return info;
    }

    int offset = 12;
    bool hasFmt = false;
    bool hasData = false;

    while (offset + 8 <= data.size()) {
        const QByteArray chunkId(data.constData() + offset, 4);
        const quint32 chunkSize = readLe32(data, offset + 4);
        const int chunkDataOffset = offset + 8;

        if (chunkDataOffset + static_cast<int>(chunkSize) > data.size()) {
            break;
        }

        if (chunkId == "fmt ") {
            if (chunkSize < 16) {
                info.error = "Некорректный WAV fmt chunk.";
                return info;
            }

            info.audioFormat = readLe16(data, chunkDataOffset + 0);
            info.channels = readLe16(data, chunkDataOffset + 2);
            info.sampleRate = readLe32(data, chunkDataOffset + 4);
            info.byteRate = readLe32(data, chunkDataOffset + 8);
            info.blockAlign = readLe16(data, chunkDataOffset + 12);
            info.bitsPerSample = readLe16(data, chunkDataOffset + 14);
            hasFmt = true;
        }
        else if (chunkId == "data") {
            info.dataOffset = chunkDataOffset;
            info.dataSize = static_cast<int>(chunkSize);
            hasData = true;
        }

        offset = chunkDataOffset + static_cast<int>(chunkSize);
        if (offset % 2 != 0) {
            ++offset;
        }
    }

    if (!hasFmt) {
        info.error = "В WAV нет fmt chunk.";
        return info;
    }

    if (!hasData || info.dataOffset < 0 || info.dataSize <= 0) {
        info.error = "В WAV нет аудиоданных.";
        return info;
    }

    if (info.audioFormat != 1 && info.audioFormat != 3) {
        info.error = "Поддерживаются только WAV PCM или WAV float.";
        return info;
    }

    if (info.channels == 0 || info.channels > 2) {
        info.error = "Поддерживается моно или стерео.";
        return info;
    }

    if (info.sampleRate == 0 || info.byteRate == 0 || info.bitsPerSample == 0) {
        info.error = "Некорректные параметры WAV.";
        return info;
    }

    info.valid = true;
    return info;
}

double sampleToDouble(const QByteArray& data, int offset, quint16 bitsPerSample, quint16 audioFormat)
{
    if (audioFormat == 3 && bitsPerSample == 32) {
        float value = 0.0f;
        static_assert(sizeof(float) == sizeof(quint32), "float must be 32-bit");
        const quint32 raw = readLe32(data, offset);
        std::memcpy(&value, &raw, sizeof(float));
        return clampDouble(static_cast<double>(value), -1.0, 1.0);
    }

    switch (bitsPerSample) {
    case 8: {
        const int value = static_cast<unsigned char>(data.at(offset));
        return (value - 128) / 128.0;
    }
    case 16:
        return readS16(data, offset) / 32768.0;
    case 24: {
        int value = (static_cast<unsigned char>(data.at(offset))) |
                    (static_cast<unsigned char>(data.at(offset + 1)) << 8) |
                    (static_cast<unsigned char>(data.at(offset + 2)) << 16);
        if (value & 0x800000) {
            value |= ~0xFFFFFF;
        }
        return value / 8388608.0;
    }
    case 32:
        return readS32(data, offset) / 2147483648.0;
    default:
        return 0.0;
    }
}

QString resultStatus(double score)
{
    if (score >= 75.0) {
        return "ok";
    }

    if (score >= 45.0) {
        return "suspicious";
    }

    return "bad";
}

QString statusTitle(const QString& status)
{
    if (status == "ok") {
        return "Запись подходит для проверки.";
    }

    if (status == "suspicious") {
        return "Запись сомнительная, лучше перезаписать.";
    }

    return "Запись плохого качества, нужна новая попытка.";
}

} // namespace

HomeworkCheckResult AudioQualityValidator::checkAudioFile(
    const QString& audioPath,
    const QString& referenceText,
    const QString& targetSound
    )
{
    HomeworkCheckResult result;
    result.referenceText = referenceText;
    result.recognizedText = "Локальная проверка без распознавания речи";

    QFile file(audioPath);
    if (!file.exists()) {
        result.success = false;
        result.result = "bad";
        result.score = 0.0;
        result.audioQualityStatus = "file_missing";
        result.audioQualityMessage = "Аудиофайл не найден.";
        result.feedback = result.audioQualityMessage;
        return result;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        result.success = false;
        result.result = "bad";
        result.score = 0.0;
        result.audioQualityStatus = "file_open_error";
        result.audioQualityMessage = "Не удалось открыть аудиофайл.";
        result.feedback = result.audioQualityMessage;
        return result;
    }

    const QByteArray data = file.readAll();
    file.close();

    if (data.size() < 4096) {
        result.success = true;
        result.result = "bad";
        result.score = 10.0;
        result.audioQualityStatus = "too_small";
        result.audioQualityMessage = "Файл слишком маленький, запись почти наверняка не сохранилась.";
        result.feedback = result.audioQualityMessage;
        return result;
    }

    const WavInfo info = parseWav(data);
    if (!info.valid) {
        result.success = true;
        result.result = "suspicious";
        result.score = 45.0;
        result.audioQualityStatus = "unsupported_format";
        result.audioQualityMessage = info.error + " Локальная проверка качества рассчитана на WAV. Файл существует, но точную громкость проверить нельзя.";
        result.feedback = result.audioQualityMessage;
        return result;
    }

    const int bytesPerSample = info.bitsPerSample / 8;
    if (bytesPerSample <= 0 || info.dataOffset + info.dataSize > data.size()) {
        result.success = true;
        result.result = "bad";
        result.score = 20.0;
        result.audioQualityStatus = "invalid_wav_data";
        result.audioQualityMessage = "Некорректный блок аудиоданных WAV.";
        result.feedback = result.audioQualityMessage;
        return result;
    }

    const int sampleCount = info.dataSize / bytesPerSample;
    const double durationSeconds = static_cast<double>(info.dataSize) / static_cast<double>(info.byteRate);

    double sumSquares = 0.0;
    double peak = 0.0;
    int clippedSamples = 0;
    int activeSamples = 0;

    for (int i = 0; i < sampleCount; ++i) {
        const int sampleOffset = info.dataOffset + i * bytesPerSample;
        const double value = sampleToDouble(data, sampleOffset, info.bitsPerSample, info.audioFormat);
        const double absValue = std::abs(value);

        sumSquares += value * value;
        peak = std::max(peak, absValue);

        if (absValue >= 0.98) {
            ++clippedSamples;
        }

        if (absValue >= 0.02) {
            ++activeSamples;
        }
    }

    const double rms = sampleCount > 0 ? std::sqrt(sumSquares / sampleCount) : 0.0;
    const double clippedRatio = sampleCount > 0 ? static_cast<double>(clippedSamples) / sampleCount : 0.0;
    const double activeRatio = sampleCount > 0 ? static_cast<double>(activeSamples) / sampleCount : 0.0;

    double score = 100.0;
    QStringList problems;

    if (durationSeconds < 0.7) {
        score -= 55.0;
        problems.append("запись слишком короткая");
    }
    else if (durationSeconds < 1.2) {
        score -= 25.0;
        problems.append("запись короткая");
    }

    if (durationSeconds > 60.0) {
        score -= 20.0;
        problems.append("запись слишком длинная");
    }

    if (info.sampleRate < 8000) {
        score -= 25.0;
        problems.append("низкая частота дискретизации");
    }

    if (rms < 0.006 || peak < 0.03 || activeRatio < 0.03) {
        score -= 55.0;
        problems.append("слишком тихо или почти тишина");
    }
    else if (rms < 0.018 || peak < 0.08) {
        score -= 25.0;
        problems.append("звук тихий");
    }

    if (clippedRatio > 0.02) {
        score -= 35.0;
        problems.append("микрофон перегружен, звук искажается");
    }
    else if (peak > 0.98) {
        score -= 15.0;
        problems.append("есть пики перегрузки");
    }

    score = clampDouble(score, 0.0, 100.0);
    const QString status = resultStatus(score);

    result.success = true;
    result.result = status;
    result.score = score;
    result.audioQualityStatus = status;

    QStringList details;
    details.append(QString("длительность: %1 сек").arg(durationSeconds, 0, 'f', 1));
    details.append(QString("RMS-громкость: %1").arg(rms, 0, 'f', 3));
    details.append(QString("пик: %1").arg(peak, 0, 'f', 3));
    details.append(QString("частота: %1 Гц").arg(info.sampleRate));

    result.audioQualityMessage = problems.isEmpty()
                                     ? "Техническое качество записи нормальное."
                                     : "Проблемы: " + problems.join(", ") + ".";

    QString feedback = statusTitle(status) + "\n" + result.audioQualityMessage + "\n" + details.join("; ") + ".";

    if (!targetSound.trimmed().isEmpty()) {
        feedback += "\nЦелевой звук: " + targetSound.trimmed() + ". Без нейронной сети проверяется качество записи, а не правильность произношения.";
    }

    result.feedback = feedback;

    QJsonObject raw;
    raw["local_check"] = true;
    raw["uses_neural_network"] = false;
    raw["result"] = result.result;
    raw["score"] = result.score;
    raw["duration_seconds"] = durationSeconds;
    raw["rms"] = rms;
    raw["peak"] = peak;
    raw["clipped_ratio"] = clippedRatio;
    raw["active_ratio"] = activeRatio;
    raw["sample_rate"] = static_cast<int>(info.sampleRate);
    raw["channels"] = static_cast<int>(info.channels);
    raw["bits_per_sample"] = static_cast<int>(info.bitsPerSample);
    result.rawJson = QString::fromUtf8(QJsonDocument(raw).toJson(QJsonDocument::Compact));

    return result;
}
