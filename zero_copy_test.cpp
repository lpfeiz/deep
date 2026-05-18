#include "ZeroCopy.h"
#include <iostream>
#include <filesystem>
#include <cstdlib>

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

    WorldModel::EntityDescriptor npcDesc{
        "NPC",
        {glm::vec3(5.0f, 1.0f, 3.0f), glm::quat(), glm::vec3(1.0f)},
        {{-0.5f, 0.0f, -0.5f}, {0.5f, 2.0f, 0.5f}}
    };

    WorldModel::EntityId npcId = world->createEntity(npcDesc);
    world->setEntityType(npcId, WorldModel::EntityType::NPC);

    std::cout << "Initial entity count: " << world->getEntityCount() << std::endl;
    std::cout << "Player ID: " << playerId.id << ", NPC ID: " << npcId.id << std::endl;

    auto zeroCopy = WorldModel::ZeroCopyFactory::create(world.get());
    
    std::string testFile = "/tmp/world_entities.bin";
    if (zeroCopy->mapFile(testFile)) {
        std::cout << "Memory mapped file successfully" << std::endl;
        std::cout << "Mapped address: " << zeroCopy->getMappedAddress() << std::endl;
        std::cout << "Mapped size: " << zeroCopy->getMappedSize() << " bytes" << std::endl;

        std::vector<WorldModel::EntityId> entitiesToWrite = {playerId, npcId};
        if (zeroCopy->writeEntities(entitiesToWrite, 0)) {
            std::cout << "Wrote " << entitiesToWrite.size() << " entities to memory" << std::endl;
        } else {
            std::cerr << "Failed to write entities" << std::endl;
            return 1;
        }

        if (zeroCopy->flush()) {
            std::cout << "Memory flushed successfully" << std::endl;
        } else {
            std::cerr << "Failed to flush memory" << std::endl;
            return 1;
        }

        std::cout << "Attempting direct entity read..." << std::endl;
        WorldModel::EntityId testId{0};
        if (zeroCopy->readEntityDirect(testId, 0)) {
            std::cout << "Direct read successful, ID: " << testId.id << std::endl;
        } else {
            std::cerr << "Direct read failed" << std::endl;
        }

        std::cout << "Unmapping file..." << std::endl;
        if (zeroCopy->unmapFile()) {
            std::cout << "File unmapped successfully" << std::endl;
        } else {
            std::cerr << "Failed to unmap file" << std::endl;
        }
    } else {
        std::cerr << "Failed to map file" << std::endl;
        return 1;
    }

    std::cout << "Creating shared mapping..." << std::endl;
    auto zeroCopyShared = WorldModel::ZeroCopyFactory::createShared(world.get(), testFile);
    if (zeroCopyShared) {
        std::cout << "Created shared memory mapping" << std::endl;
        
        if (zeroCopyShared->isMapped()) {
            std::cout << "Shared mapping is active" << std::endl;
            
            std::cout << "Testing direct read from shared mapping..." << std::endl;
            WorldModel::EntityId testId2{0};
            if (zeroCopyShared->readEntityDirect(testId2, 0)) {
                std::cout << "Shared direct read successful, ID: " << testId2.id << std::endl;
            } else {
                std::cerr << "Shared direct read failed" << std::endl;
            }
        }
        
        std::cout << "Unmapping shared mapping..." << std::endl;
        if (!zeroCopyShared->unmapFile()) {
            std::cerr << "Failed to unmap shared file" << std::endl;
        }
    } else {
        std::cerr << "Failed to create shared mapping" << std::endl;
    }

    std::cout << "\nFinal entity count: " << world->getEntityCount() << std::endl;
    
    return 0;
}
