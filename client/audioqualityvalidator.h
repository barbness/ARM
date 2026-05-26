#ifndef AUDIOQUALITYVALIDATOR_H
#define AUDIOQUALITYVALIDATOR_H

#include <QString>

#include "databasemanager.h"

class AudioQualityValidator
{
public:
    // Локальная проверка аудио без сервера и без нейронной сети.
    // Проверяет только техническое качество записи: файл, формат WAV/PCM,
    // длительность, громкость, тишину и перегрузку микрофона.
    static HomeworkCheckResult checkAudioFile(
        const QString& audioPath,
        const QString& referenceText = QString(),
        const QString& targetSound = QString()
        );
};

#endif // AUDIOQUALITYVALIDATOR_H
