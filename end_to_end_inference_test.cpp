#include "EndToEndInference.h"
#include <iostream>
#include <thread>
#include <chrono>

int main() {
    auto world = WorldModel::WorldModelFactory::create();

    WorldModel::EntityDescriptor playerDesc{
        "Player",
        {glm::vec3(0.0f, 1.0f, 0.0f), glm::quat(), glm::vec3(1.0f)},
        {{-0.5f, 0.0f, -0.5f}, {0.5f, 2.0f, 0.5f}}
    };

    WorldModel::EntityId playerId = world->createEntity(playerDesc);
    world->setEntityType(playerId, WorldModel::EntityType::PLAYER);

    WorldModel::VelocityComponent vel{glm::vec3(1.0f, 0.0f, 0.5f), glm::vec3(0.0f)};
    world->addComponent(playerId, vel);

    WorldModel::EntityDescriptor npcDesc{
        "NPC",
        {glm::vec3(10.0f, 1.0f, 5.0f), glm::quat(), glm::vec3(1.0f)},
        {{-0.5f, 0.0f, -0.5f}, {0.5f, 2.0f, 0.5f}}
    };

    WorldModel::EntityId npcId = world->createEntity(npcDesc);
    world->setEntityType(npcId, WorldModel::EntityType::NPC);

    std::cout << "Initial entity count: " << world->getEntityCount() << std::endl;

    auto inference = WorldModel::EndToEndInferenceFactory::create(world.get());
    
    inference->setUpdateInterval(50);
    
    inference->registerUpdateCallback([](const WorldModel::EntityId& id, const WorldModel::Transform& transform) {
        std::cout << "Entity " << id.id << " updated: (" 
                  << transform.position.x << ", " 
                  << transform.position.y << ", " 
                  << transform.position.z << ")" << std::endl;
    });

    std::cout << "\nStarting inference engine..." << std::endl;
    inference->start();

    std::this_thread::sleep_for(std::chrono::seconds(1));

    std::cout << "\nTaking state snapshot..." << std::endl;
    WorldModel::StateSnapshot snapshot;
    if (inference->snapshotState(snapshot)) {
        std::cout << "Snapshot captured at timestamp: " << snapshot.timestamp << std::endl;
        std::cout << "Entities in snapshot: " << snapshot.entities.size() << std::endl;
    }

    uint64_t futureTime = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count() + 1000;
    
    std::cout << "\nPredicting entity state at time: " << futureTime << std::endl;
    
    auto prediction = inference->predictEntityState(playerId, futureTime);
    if (prediction.success) {
        std::cout << "Prediction successful with confidence: " << prediction.confidence << std::endl;
        std::cout << "Predicted position: (" 
                  << prediction.predictedTransform.position.x << ", " 
                  << prediction.predictedTransform.position.y << ", " 
                  << prediction.predictedTransform.position.z << ")" << std::endl;
    }

    std::cout << "\nPredicting all entities..." << std::endl;
    auto allPredictions = inference->predictAllEntities(futureTime);
    std::cout << "Predicted " << allPredictions.size() << " entities" << std::endl;

    std::cout << "\nSending state update..." << std::endl;
    if (inference->sendStateUpdate(playerId)) {
        std::cout << "State update sent successfully" << std::endl;
    }

    std::cout << "Pending updates: " << inference->getPendingUpdatesCount() << std::endl;

    std::cout << "\nStopping inference engine..." << std::endl;
    inference->stop();

    std::cout << "\nFinal entity count: " << world->getEntityCount() << std::endl;
    
    return 0;
}
