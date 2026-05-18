#pragma once

#include "WorldModelInterface.h"
#include "ZeroCopy.h"
#include <vector>
#include <queue>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <thread>

namespace WorldModel {

struct StateSnapshot {
    uint64_t timestamp;
    std::vector<EntityId> entities;
    std::unordered_map<EntityId, Transform> transforms;
    std::unordered_map<EntityId, VelocityComponent> velocities;
};

struct PredictionResult {
    bool success;
    EntityId entityId;
    Transform predictedTransform;
    float confidence;
    uint64_t predictionTime;
};

class IEndToEndInference {
public:
    virtual ~IEndToEndInference() = default;

    virtual bool start() = 0;
    virtual bool stop() = 0;
    virtual bool isRunning() const = 0;

    virtual bool snapshotState(StateSnapshot& outSnapshot) = 0;
    virtual bool restoreState(const StateSnapshot& snapshot) = 0;

    virtual PredictionResult predictEntityState(EntityId id, uint64_t targetTime) = 0;
    virtual std::vector<PredictionResult> predictAllEntities(uint64_t targetTime) = 0;

    virtual bool synchronizeWithRemote(const std::string& remoteAddress) = 0;
    virtual bool sendStateUpdate(EntityId id) = 0;
    virtual bool receiveStateUpdates() = 0;

    virtual void setUpdateInterval(uint32_t milliseconds) = 0;
    virtual uint32_t getUpdateInterval() const = 0;

    virtual size_t getPendingUpdatesCount() const = 0;
    virtual void clearPendingUpdates() = 0;

    using StateUpdateCallback = std::function<void(const EntityId&, const Transform&)>;
    virtual void registerUpdateCallback(StateUpdateCallback callback) = 0;

    virtual uint64_t getCurrentTimestamp() const = 0;
};

class EndToEndInferenceFactory {
public:
    static std::unique_ptr<IEndToEndInference> create(IWorldModel* worldModel);
    static std::unique_ptr<IEndToEndInference> createWithZeroCopy(IWorldModel* worldModel, 
                                                                   IZeroCopy* zeroCopy);
};

class EndToEndInferenceImpl : public IEndToEndInference {
private:
    IWorldModel* worldModel_;
    IZeroCopy* zeroCopy_;
    std::atomic<bool> running_;
    std::thread updateThread_;
    uint32_t updateIntervalMs_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    
    std::queue<std::pair<EntityId, Transform>> pendingUpdates_;
    std::unordered_map<EntityId, std::vector<std::pair<uint64_t, Transform>>> history_;
    StateUpdateCallback callback_;

    uint64_t getCurrentTimestampImpl() const;
    void updateLoop();
    Transform interpolateTransform(const Transform& start, const Transform& end, float t) const;
    Transform extrapolateTransform(const std::vector<std::pair<uint64_t, Transform>>& history, 
                                    uint64_t targetTime) const;

public:
    explicit EndToEndInferenceImpl(IWorldModel* worldModel);
    EndToEndInferenceImpl(IWorldModel* worldModel, IZeroCopy* zeroCopy);
    ~EndToEndInferenceImpl() override;

    bool start() override;
    bool stop() override;
    bool isRunning() const override;

    bool snapshotState(StateSnapshot& outSnapshot) override;
    bool restoreState(const StateSnapshot& snapshot) override;

    PredictionResult predictEntityState(EntityId id, uint64_t targetTime) override;
    std::vector<PredictionResult> predictAllEntities(uint64_t targetTime) override;

    bool synchronizeWithRemote(const std::string& remoteAddress) override;
    bool sendStateUpdate(EntityId id) override;
    bool receiveStateUpdates() override;

    void setUpdateInterval(uint32_t milliseconds) override;
    uint32_t getUpdateInterval() const override;

    size_t getPendingUpdatesCount() const override;
    void clearPendingUpdates() override;

    void registerUpdateCallback(StateUpdateCallback callback) override;

    uint64_t getCurrentTimestamp() const override;
};

}
