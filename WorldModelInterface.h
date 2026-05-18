#pragma once

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <typeinfo>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace WorldModel {

struct EntityId {
    uint64_t id;
    bool operator==(const EntityId& other) const { return id == other.id; }
};

struct PositionComponent {
    glm::vec3 position;
    glm::quat rotation;
};

struct VelocityComponent {
    glm::vec3 linear;
    glm::vec3 angular;
};

struct Transform {
    glm::vec3 position;
    glm::quat rotation;
    glm::vec3 scale;
};

struct BoundingBox {
    glm::vec3 min;
    glm::vec3 max;
};

struct EntityDescriptor {
    std::string name;
    Transform transform;
    BoundingBox bounds;
};

enum class EntityType {
    UNKNOWN,
    PLAYER,
    NPC,
    OBJECT,
    TERRAIN,
    LIGHT,
    CAMERA
};

class IWorldModel {
public:
    virtual ~IWorldModel() = default;

    virtual EntityId createEntity(const EntityDescriptor& descriptor) = 0;
    virtual bool destroyEntity(EntityId id) = 0;
    virtual bool entityExists(EntityId id) const = 0;

    virtual bool setEntityType(EntityId id, EntityType type) = 0;
    virtual EntityType getEntityType(EntityId id) const = 0;

    virtual bool setTransform(EntityId id, const Transform& transform) = 0;
    virtual bool getTransform(EntityId id, Transform& out_transform) const = 0;

    virtual bool setPosition(EntityId id, const glm::vec3& position) = 0;
    virtual bool getPosition(EntityId id, glm::vec3& out_position) const = 0;

    virtual bool setRotation(EntityId id, const glm::quat& rotation) = 0;
    virtual bool getRotation(EntityId id, glm::quat& out_rotation) const = 0;

    virtual bool setScale(EntityId id, const glm::vec3& scale) = 0;
    virtual bool getScale(EntityId id, glm::vec3& out_scale) const = 0;

    virtual bool addComponent(EntityId id, const PositionComponent& component) = 0;
    virtual bool addComponent(EntityId id, const VelocityComponent& component) = 0;
    
    virtual bool getComponent(EntityId id, PositionComponent& out_component) const = 0;
    virtual bool getComponent(EntityId id, VelocityComponent& out_component) const = 0;
    
    virtual bool hasComponent(EntityId id, const std::type_info& type) const = 0;

    virtual std::vector<EntityId> findEntitiesByType(EntityType type) const = 0;
    virtual std::vector<EntityId> findEntitiesInBounds(const BoundingBox& bounds) const = 0;

    virtual void update(float deltaTime) = 0;
    virtual void clear() = 0;
    
    virtual size_t getEntityCount() const = 0;
};

class WorldModelFactory {
public:
    static std::unique_ptr<IWorldModel> create();
};

}

namespace std {
    template<> struct hash<WorldModel::EntityId> {
        size_t operator()(const WorldModel::EntityId& eid) const {
            return hash<uint64_t>()(eid.id);
        }
    };
}
