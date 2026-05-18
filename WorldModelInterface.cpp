#include "WorldModelInterface.h"
#include <typeindex>
#include <memory>

namespace WorldModel {

class WorldModelImpl : public IWorldModel {
private:
    struct EntityData {
        std::string name;
        EntityType type;
        Transform transform;
        BoundingBox bounds;
        std::unordered_map<std::type_index, std::shared_ptr<void>> components;
    };

    std::unordered_map<EntityId, EntityData> entities_;
    uint64_t nextEntityId_ = 1;

public:
    EntityId createEntity(const EntityDescriptor& descriptor) override {
        EntityId id{nextEntityId_++};
        entities_[id] = {
            descriptor.name,
            EntityType::UNKNOWN,
            descriptor.transform,
            descriptor.bounds,
            {}
        };
        return id;
    }

    bool destroyEntity(EntityId id) override {
        return entities_.erase(id) > 0;
    }

    bool entityExists(EntityId id) const override {
        return entities_.find(id) != entities_.end();
    }

    bool setEntityType(EntityId id, EntityType type) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.type = type;
        return true;
    }

    EntityType getEntityType(EntityId id) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return EntityType::UNKNOWN;
        return it->second.type;
    }

    bool setTransform(EntityId id, const Transform& transform) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.transform = transform;
        return true;
    }

    bool getTransform(EntityId id, Transform& out_transform) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        out_transform = it->second.transform;
        return true;
    }

    bool setPosition(EntityId id, const glm::vec3& position) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.transform.position = position;
        return true;
    }

    bool getPosition(EntityId id, glm::vec3& out_position) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        out_position = it->second.transform.position;
        return true;
    }

    bool setRotation(EntityId id, const glm::quat& rotation) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.transform.rotation = rotation;
        return true;
    }

    bool getRotation(EntityId id, glm::quat& out_rotation) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        out_rotation = it->second.transform.rotation;
        return true;
    }

    bool setScale(EntityId id, const glm::vec3& scale) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.transform.scale = scale;
        return true;
    }

    bool getScale(EntityId id, glm::vec3& out_scale) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        out_scale = it->second.transform.scale;
        return true;
    }

    bool addComponent(EntityId id, const PositionComponent& component) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.components[std::type_index(typeid(PositionComponent))] = 
            std::make_shared<PositionComponent>(component);
        return true;
    }

    bool addComponent(EntityId id, const VelocityComponent& component) override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        it->second.components[std::type_index(typeid(VelocityComponent))] = 
            std::make_shared<VelocityComponent>(component);
        return true;
    }

    bool getComponent(EntityId id, PositionComponent& out_component) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        auto compIt = it->second.components.find(std::type_index(typeid(PositionComponent)));
        if (compIt == it->second.components.end()) return false;
        out_component = *std::static_pointer_cast<PositionComponent>(compIt->second);
        return true;
    }

    bool getComponent(EntityId id, VelocityComponent& out_component) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        auto compIt = it->second.components.find(std::type_index(typeid(VelocityComponent)));
        if (compIt == it->second.components.end()) return false;
        out_component = *std::static_pointer_cast<VelocityComponent>(compIt->second);
        return true;
    }

    bool hasComponent(EntityId id, const std::type_info& type) const override {
        auto it = entities_.find(id);
        if (it == entities_.end()) return false;
        return it->second.components.find(std::type_index(type)) != it->second.components.end();
    }

    std::vector<EntityId> findEntitiesByType(EntityType type) const override {
        std::vector<EntityId> result;
        for (const auto& pair : entities_) {
            if (pair.second.type == type) {
                result.push_back(pair.first);
            }
        }
        return result;
    }

    std::vector<EntityId> findEntitiesInBounds(const BoundingBox& bounds) const override {
        std::vector<EntityId> result;
        for (const auto& pair : entities_) {
            const glm::vec3& pos = pair.second.transform.position;
            if (pos.x >= bounds.min.x && pos.x <= bounds.max.x &&
                pos.y >= bounds.min.y && pos.y <= bounds.max.y &&
                pos.z >= bounds.min.z && pos.z <= bounds.max.z) {
                result.push_back(pair.first);
            }
        }
        return result;
    }

    void update(float deltaTime) override {
        for (auto& pair : entities_) {
            auto& entity = pair.second;
            auto velIt = entity.components.find(std::type_index(typeid(VelocityComponent)));
            auto posIt = entity.components.find(std::type_index(typeid(PositionComponent)));
            
            if (velIt != entity.components.end() && posIt != entity.components.end()) {
                auto vel = std::static_pointer_cast<VelocityComponent>(velIt->second);
                auto pos = std::static_pointer_cast<PositionComponent>(posIt->second);
                
                pos->position += vel->linear * deltaTime;
                
                entity.transform.position = pos->position;
            }
        }
    }

    void clear() override {
        entities_.clear();
        nextEntityId_ = 1;
    }

    size_t getEntityCount() const override {
        return entities_.size();
    }
};

std::unique_ptr<IWorldModel> WorldModelFactory::create() {
    return std::make_unique<WorldModelImpl>();
}

}
