#ifndef AUDIOPLAYBACKENGINE_H
#define AUDIOPLAYBACKENGINE_H

#include "ParametricEq.h"
#include "PcmPlaybackIODevice.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QMutex>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <memory>
#include <vector>

#include <atomic>

struct AudioBuildResult {
    bool success{false};
    bool cancelled{false};
    bool metadataOnly{false};
    QString errorMessage;
    QByteArray pcmInt16;
    QVector<float> peaks;
    int sampleRateHz{44100};
    int channelCount{2};
    int tempoPercent{100};
    qint64 durationMs{0};
    qint64 segmentSourceStartMs{0};
    qint64 segmentSourceEndMs{0};
    quint64 buildGeneration{0};
};

Q_DECLARE_METATYPE(AudioBuildResult)

struct SampleRequest {
    qint64 frameIndex{0};
    int channelIndex{0};
    int channelCount{2};
    int sampleRateHz{44100};
    qint64 decodeStartFrame{0};
    qint64 decodeEndFrame{0};
};

class AudioProcessorWorker;

class AudioPlaybackEngine : public QObject {
    Q_OBJECT

  public:
    explicit AudioPlaybackEngine(QObject *parent = nullptr);
    ~AudioPlaybackEngine() override;

    struct BuildParameters {
        enum class Mode { MetadataAndPeaks, PlaybackSegment };

        QString sourceFilePath;
        Mode mode{Mode::MetadataAndPeaks};
        qint64 regionStartMs{0};
        qint64 regionEndMs{0};
        int sourceSampleRateHz{0};
        int tempoPercent{100};
        QString eqPresetId;
        quint64 buildGeneration{0};
        std::atomic_bool *cancelRequested{nullptr};
    };

    void loadFile(const QString &filePath);
    void cancelProcessing();
    void play();
    void pause();
    void stop();
    /** Starts at a source-file position. Does not rewind to the region start. */
    void playFromSourceMs(qint64 sourceMs);
    /** Moves the playhead. Restarts the sink when already playing. */
    void seekSourceMs(qint64 sourceMs);
    void setTempoPercent(int tempoPercent);
    void commitTempoPercent();
    /** Builds the playback buffer without starting. No-op when that buffer is already current. */
    void preparePlaybackSegment();
    /** Linear output gain in the range 0..1. Applied to the current sink immediately. */
    void setOutputVolume(float volume);
    [[nodiscard]] float outputVolume() const;
    void setEqPresetId(const QString &presetId);
    void setRegionMs(qint64 regionStartMs, qint64 regionEndMs);
    void setLoopEnabled(bool enabled);

    [[nodiscard]] bool isPlaying() const;
    [[nodiscard]] bool isLoading() const;
    [[nodiscard]] const QString &processingStage() const;
    [[nodiscard]] int processingProgress() const;
    [[nodiscard]] qint64 positionMs() const;
    [[nodiscard]] qint64 durationMs() const;
    [[nodiscard]] const QVector<float> &peaks() const;
    [[nodiscard]] const QString &lastError() const;
    [[nodiscard]] bool hasPlaybackData() const;
    [[nodiscard]] static QByteArray floatToInt16(const std::vector<float> &samples);
    [[nodiscard]] static std::vector<float>
    decodeFileToFloat(const QString &filePath, SampleRequest request, QString &errorMessage,
                      const std::atomic_bool *cancelRequested = nullptr);

  signals:
    void playingChanged();
    void loadingChanged();
    void processingStageChanged();
    void processingProgressChanged();
    void positionMsChanged();
    void durationMsChanged();
    void peaksChanged();
    void errorChanged();
    void playbackReadyChanged();
    void requestProcess(AudioPlaybackEngine::BuildParameters params);

  private:
    void scheduleRebuild(bool immediate);
    void startRebuild();
    void startSegmentBuild();
    void handleRebuildFinished(const AudioBuildResult &result);
    void applyBuildResult(const AudioBuildResult &result);
    void applyMetadataResult(const AudioBuildResult &result);
    void destroyAudioSink();
    void teardownActivePlayback();
    bool ensureAudioSink();
    void restartSinkFromPosition(qint64 positionMs);
    void updatePlaybackFormat(const SampleRequest &request);
    void syncLoopRegionToEngine();
    void handleSinkStateChanged(QAudio::State state);
    void beginPlaybackFromSink();
    void setProcessingState(const QString &stage, int progressPercent);
    void dispatchProcess(BuildParameters params);
    [[nodiscard]] qint64 bytesToMs(qint64 bytes) const;
    [[nodiscard]] qint64 msToBytes(qint64 millisecond) const;
    [[nodiscard]] qint64 sourceMsToPlaybackBytes(qint64 sourceMs) const;
    [[nodiscard]] qint64 sourceMsFromPlaybackBytes(qint64 playbackBytes) const;

    PcmPlaybackIODevice m_playbackDevice;
    std::unique_ptr<QAudioSink> m_audioSink;
    QAudioFormat m_audioFormat;
    QTimer m_positionTimer;
    QTimer m_tempoDebounceTimer;

    QThread *m_workerThread{nullptr};
    AudioProcessorWorker *m_worker{nullptr};

    QString m_sourceFilePath;
    int m_sourceChannelCount{2};
    int m_sourceSampleRateHz{44100};
    qint64 m_sourceDurationMs{0};
    qint64 m_segmentSourceStartMs{0};
    qint64 m_segmentSourceEndMs{0};

    int m_pendingTempoPercent{100};
    int m_appliedTempoPercent{100};
    float m_outputVolume{1.f};

    QString m_eqPresetId = QStringLiteral("flat");
    qint64 m_regionStartMs{0};
    qint64 m_regionEndMs{0};

    bool m_loopEnabled{false};
    bool m_playing{false};
    bool m_loading{false};

    QString m_processingStage;
    int m_processingProgress{-1};

    QVector<float> m_peaks;

    QString m_lastError;
    quint64 m_bufferGeneration{0};
    quint64 m_buildGeneration{0};

    bool m_resumeAfterRebuild{false};

    qint64 m_resumePositionMs{0};

    bool m_pauseRequested{false};
    bool m_autoPlayAfterSegmentBuild{false};
    /** Source position for the next autoplay, or -1 to start at the region. */
    qint64 m_pendingStartSourceMs{-1};
    /** After the in-flight build, run another segment build (tempo changed or not yet rendered). */
    bool m_rebuildSegmentWhenIdle{false};

    QString m_activeLoadPath;

    std::atomic_bool m_cancelRequested{false};

    mutable QMutex m_mutex;
};

#endif // AUDIOPLAYBACKENGINE_H
