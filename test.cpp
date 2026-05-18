#include "WorldModelInterface.h"
#include <iostream>

int main() {
    auto world = WorldModel::WorldModelFactory::create();

    WorldModel::EntityDescriptor playerDesc{
        "Player",
        {glm::vec3(0.0f, 1.0f, 0.0f), glm::quat(), glm::vec3(1.0f)},
        {{-0.5f, 0.0f, -0.5f}, {0.5f, 2.0f, 0.5f}}
    };

    WorldModel::EntityId playerId = world->createEntity(playerDesc);
    world->setEntityType(playerId, WorldModel::EntityType::PLAYER);

    WorldModel::VelocityComponent vel{glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f)};
    world->addComponent(playerId, vel);

    WorldModel::PositionComponent pos{glm::vec3(0.0f, 1.0f, 0.0f), glm::quat()};
    world->addComponent(playerId, pos);

    std::cout << "Entity count: " << world->getEntityCount() << std::endl;

    world->update(1.0f);

    glm::vec3 newPos;
    if (world->getPosition(playerId, newPos)) {
        std::cout << "Player position: (" 
                  << newPos.x << ", " << newPos.y << ", " << newPos.z << ")" << std::endl;
    }

    auto npcs = world->findEntitiesByType(WorldModel::EntityType::NPC);
    std::cout << "NPC count: " << npcs.size() << std::endl;

    WorldModel::BoundingBox searchBounds{{-10.0f, -10.0f, -10.0f}, {10.0f, 10.0f, 10.0f}};
    auto inBounds = world->findEntitiesInBounds(searchBounds);
    std::cout << "Entities in bounds: " << inBounds.size() << std::endl;

    world->destroyEntity(playerId);
    std::cout << "Entity count after destroy: " << world->getEntityCount() << std::endl;

    return 0;
}
