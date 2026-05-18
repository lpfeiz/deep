#include "EndToEndInference.h"
#include <cmath>
#include <algorithm>
#include <thread>

namespace WorldModel {

EndToEndInferenceImpl::EndToEndInferenceImpl(IWorldModel* worldModel)
    : worldModel_(worldModel),
      zeroCopy_(nullptr),
      running_(false),
      updateIntervalMs_(100) {
}

EndToEndInferenceImpl::EndToEndInferenceImpl(IWorldModel* worldModel, IZeroCopy* zeroCopy)
    : worldModel_(worldModel),
      zeroCopy_(zeroCopy),
      running_(false),
      updateIntervalMs_(100) {
}

EndToEndInferenceImpl::~EndToEndInferenceImpl() {
    stop();
}

uint64_t EndToEndInferenceImpl::getCurrentTimestampImpl() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

uint64_t EndToEndInferenceImpl::getCurrentTimestamp() const {
    return getCurrentTimestampImpl();
}

bool EndToEndInferenceImpl::start() {
    if (running_.load()) {
        return false;
    }
    
    running_.store(true);
    updateThread_ = std::thread(&EndToEndInferenceImpl::updateLoop, this);
    
    return true;
}

bool EndToEndInferenceImpl::stop() {
    if (!running_.load()) {
        return false;
    }
    
    running_.store(false);
    cv_.notify_all();
    
    if (updateThread_.joinable()) {
        updateThread_.join();
    }
    
    return true;
}

bool EndToEndInferenceImpl::isRunning() const {
    return running_.load();
}

void EndToEndInferenceImpl::updateLoop() {
    while (running_.load()) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        auto now = getCurrentTimestampImpl();
        
        auto playerEntities = worldModel_->findEntitiesByType(EntityType::PLAYER);
        auto npcEntities = worldModel_->findEntitiesByType(EntityType::NPC);
        
        for (const auto& id : playerEntities) {
            Transform transform;
            if (worldModel_->getTransform(id, transform)) {
                history_[id].emplace_back(now, transform);
                
                if (history_[id].size() > 60) {
                    history_[id].erase(history_[id].begin());
                }
                
                if (callback_) {
                    callback_(id, transform);
                }
            }
        }
        
        for (const auto& id : npcEntities) {
            Transform transform;
            if (worldModel_->getTransform(id, transform)) {
                history_[id].emplace_back(now, transform);
                
                if (history_[id].size() > 60) {
                    history_[id].erase(history_[id].begin());
                }
                
                if (callback_) {
                    callback_(id, transform);
                }
            }
        }
        
        cv_.wait_for(lock, std::chrono::milliseconds(updateIntervalMs_));
    }
}

bool EndToEndInferenceImpl::snapshotState(StateSnapshot& outSnapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    outSnapshot.timestamp = getCurrentTimestampImpl();
    
    auto entityTypes = {EntityType::PLAYER, EntityType::NPC, EntityType::OBJECT};
    
    for (EntityType type : entityTypes) {
        auto entities = worldModel_->findEntitiesByType(type);
        outSnapshot.entities.insert(outSnapshot.entities.end(), entities.begin(), entities.end());
        
        for (const auto& id : entities) {
            Transform transform;
            if (worldModel_->getTransform(id, transform)) {
                outSnapshot.transforms[id] = transform;
            }
            
            VelocityComponent velocity;
            if (worldModel_->getComponent(id, velocity)) {
                outSnapshot.velocities[id] = velocity;
            }
        }
    }
    
    return true;
}

bool EndToEndInferenceImpl::restoreState(const StateSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    for (const auto& id : snapshot.entities) {
        auto transformIt = snapshot.transforms.find(id);
        if (transformIt != snapshot.transforms.end()) {
            worldModel_->setTransform(id, transformIt->second);
        }
        
        auto velocityIt = snapshot.velocities.find(id);
        if (velocityIt != snapshot.velocities.end()) {
            worldModel_->addComponent(id, velocityIt->second);
        }
    }
    
    return true;
}

Transform EndToEndInferenceImpl::interpolateTransform(const Transform& start, 
                                                      const Transform& end, 
                                                      float t) const {
    Transform result;
    result.position = glm::mix(start.position, end.position, t);
    result.rotation = glm::slerp(start.rotation, end.rotation, t);
    result.scale = glm::mix(start.scale, end.scale, t);
    return result;
}

Transform EndToEndInferenceImpl::extrapolateTransform(
    const std::vector<std::pair<uint64_t, Transform>>& history, 
    uint64_t targetTime) const {
    
    if (history.size() < 2) {
        return history.empty() ? Transform{} : history.back().second;
    }
    
    const auto& latest = history.back();
    const auto& previous = history[history.size() - 2];
    
    uint64_t deltaTime = latest.first - previous.first;
    if (deltaTime == 0) {
        return latest.second;
    }
    
    float velocityFactor = static_cast<float>(targetTime - latest.first) / 
                          static_cast<float>(deltaTime);
    
    glm::vec3 posDelta = latest.second.position - previous.second.position;
    
    Transform result;
    result.position = latest.second.position + posDelta * velocityFactor;
    result.rotation = latest.second.rotation;
    result.scale = latest.second.scale;
    
    return result;
}

PredictionResult EndToEndInferenceImpl::predictEntityState(EntityId id, uint64_t targetTime) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    PredictionResult result;
    result.success = false;
    result.entityId = id;
    result.confidence = 0.0f;
    
    auto historyIt = history_.find(id);
    if (historyIt == history_.end() || historyIt->second.empty()) {
        return result;
    }
    
    const auto& history = historyIt->second;
    uint64_t now = getCurrentTimestampImpl();
    
    if (targetTime <= now) {
        auto it = std::lower_bound(history.begin(), history.end(), targetTime,
            [](const auto& pair, uint64_t time) { return pair.first < time; });
        
        if (it != history.begin()) {
            auto prev = std::prev(it);
            if (it != history.end()) {
                float t = static_cast<float>(targetTime - prev->first) / 
                         static_cast<float>(it->first - prev->first);
                result.predictedTransform = interpolateTransform(prev->second, it->second, t);
                result.confidence = 1.0f;
            } else {
                result.predictedTransform = prev->second;
                result.confidence = 1.0f;
            }
        } else if (!history.empty()) {
            result.predictedTransform = history.front().second;
            result.confidence = 1.0f;
        }
    } else {
        if (history.size() >= 2) {
            result.predictedTransform = extrapolateTransform(history, targetTime);
            
            uint64_t extrapolationTime = targetTime - history.back().first;
            float maxExtrapolation = 5000.0f;
            result.confidence = std::max(0.0f, 1.0f - extrapolationTime / maxExtrapolation);
        } else {
            result.predictedTransform = history.back().second;
            result.confidence = 0.5f;
        }
    }
    
    result.success = true;
    result.predictionTime = targetTime;
    
    return result;
}

std::vector<PredictionResult> EndToEndInferenceImpl::predictAllEntities(uint64_t targetTime) {
    std::vector<PredictionResult> results;
    
    auto entities = worldModel_->findEntitiesByType(EntityType::PLAYER);
    auto npcs = worldModel_->findEntitiesByType(EntityType::NPC);
    entities.insert(entities.end(), npcs.begin(), npcs.end());
    
    for (const auto& id : entities) {
        auto result = predictEntityState(id, targetTime);
        if (result.success) {
            results.push_back(result);
        }
    }
    
    return results;
}

bool EndToEndInferenceImpl::synchronizeWithRemote(const std::string& remoteAddress) {
    if (!zeroCopy_) {
        return false;
    }
    
    if (!zeroCopy_->isMapped()) {
        return false;
    }
    
    StateSnapshot snapshot;
    if (!snapshotState(snapshot)) {
        return false;
    }
    
    std::vector<EntityId> entitiesToSync;
    for (const auto& id : snapshot.entities) {
        entitiesToSync.push_back(id);
    }
    
    return zeroCopy_->writeEntities(entitiesToSync, 0);
}

bool EndToEndInferenceImpl::sendStateUpdate(EntityId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    Transform transform;
    if (!worldModel_->getTransform(id, transform)) {
        return false;
    }
    
    pendingUpdates_.emplace(id, transform);
    
    if (zeroCopy_) {
        size_t offset = id.id * sizeof(MemoryMappedEntity);
        return zeroCopy_->writeEntityDirect(id, offset);
    }
    
    return true;
}

bool EndToEndInferenceImpl::receiveStateUpdates() {
    if (!zeroCopy_) {
        return false;
    }
    
    if (!zeroCopy_->isMapped()) {
        return false;
    }
    
    auto entities = zeroCopy_->readEntities(0, 100);
    
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& id : entities) {
        Transform transform;
        if (worldModel_->getTransform(id, transform)) {
            pendingUpdates_.emplace(id, transform);
            
            if (callback_) {
                callback_(id, transform);
            }
        }
    }
    
    return true;
}

void EndToEndInferenceImpl::setUpdateInterval(uint32_t milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    updateIntervalMs_ = milliseconds;
    cv_.notify_all();
}

uint32_t EndToEndInferenceImpl::getUpdateInterval() const {
    return updateIntervalMs_;
}

size_t EndToEndInferenceImpl::getPendingUpdatesCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pendingUpdates_.size();
}

void EndToEndInferenceImpl::clearPendingUpdates() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!pendingUpdates_.empty()) {
        pendingUpdates_.pop();
    }
}

void EndToEndInferenceImpl::registerUpdateCallback(StateUpdateCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    callback_ = callback;
}

std::unique_ptr<IEndToEndInference> EndToEndInferenceFactory::create(IWorldModel* worldModel) {
    return std::make_unique<EndToEndInferenceImpl>(worldModel);
}

std::unique_ptr<IEndToEndInference> EndToEndInferenceFactory::createWithZeroCopy(
    IWorldModel* worldModel, IZeroCopy* zeroCopy) {
    return std::make_unique<EndToEndInferenceImpl>(worldModel, zeroCopy);
}

}
