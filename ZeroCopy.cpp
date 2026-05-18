#include "ZeroCopy.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <algorithm>
#include <iostream>

namespace WorldModel {

ZeroCopyMemoryMapped::ZeroCopyMemoryMapped(IWorldModel* worldModel)
    : worldModel_(worldModel),
      mappedAddress_(nullptr),
      mappedSize_(0),
      fileDescriptor_(-1),
      filename_("") {
}

ZeroCopyMemoryMapped::~ZeroCopyMemoryMapped() {
    unmapFile();
}

bool ZeroCopyMemoryMapped::mapFile(const std::string& filename) {
    if (isMapped()) {
        return false;
    }

    fileDescriptor_ = open(filename.c_str(), O_RDWR);
    if (fileDescriptor_ == -1) {
        fileDescriptor_ = open(filename.c_str(), O_RDWR | O_CREAT, 0644);
        if (fileDescriptor_ == -1) {
            return false;
        }
    }

    struct stat fileStat;
    if (fstat(fileDescriptor_, &fileStat) == -1) {
        close(fileDescriptor_);
        fileDescriptor_ = -1;
        return false;
    }

    mappedSize_ = fileStat.st_size;
    
    if (mappedSize_ == 0) {
        mappedSize_ = 1024 * 1024;
        if (ftruncate(fileDescriptor_, mappedSize_) == -1) {
            close(fileDescriptor_);
            fileDescriptor_ = -1;
            return false;
        }
    }

    mappedAddress_ = mmap(nullptr, mappedSize_, PROT_READ | PROT_WRITE,
                           MAP_SHARED, fileDescriptor_, 0);
    
    if (mappedAddress_ == MAP_FAILED) {
        mappedAddress_ = nullptr;
        close(fileDescriptor_);
        fileDescriptor_ = -1;
        return false;
    }

    filename_ = filename;
    return true;
}

bool ZeroCopyMemoryMapped::unmapFile() {
    if (!isMapped()) {
        return true;
    }

    bool success = true;
    
    if (msync(mappedAddress_, mappedSize_, MS_SYNC) == -1) {
        success = false;
    }

    if (munmap(mappedAddress_, mappedSize_) == -1) {
        success = false;
    }

    if (fileDescriptor_ != -1) {
        close(fileDescriptor_);
        fileDescriptor_ = -1;
    }

    mappedAddress_ = nullptr;
    mappedSize_ = 0;
    filename_ = "";
    
    return success;
}

bool ZeroCopyMemoryMapped::writeEntities(const std::vector<EntityId>& entityIds, 
                                          uint64_t offset) {
    if (!isMapped() || worldModel_ == nullptr) {
        return false;
    }

    uint8_t* dest = static_cast<uint8_t*>(mappedAddress_) + offset;
    size_t remaining = mappedSize_ - offset;

    for (const auto& id : entityIds) {
        size_t needed = sizeof(MemoryMappedEntity);
        if (remaining < needed) {
            return false;
        }

        if (!writeEntityToMemory(id, dest)) {
            return false;
        }

        dest += needed;
        remaining -= needed;
    }

    return true;
}

std::vector<EntityId> ZeroCopyMemoryMapped::readEntities(uint64_t offset, 
                                                          size_t count) {
    std::vector<EntityId> result;
    
    if (!isMapped() || worldModel_ == nullptr) {
        return result;
    }

    if (offset >= mappedSize_) {
        return result;
    }

    uint8_t* src = static_cast<uint8_t*>(mappedAddress_) + offset;
    size_t remaining = mappedSize_ - offset;
    size_t entitySize = sizeof(MemoryMappedEntity);

    for (size_t i = 0; i < count && remaining >= entitySize; ++i) {
        EntityId id;
        if (!readEntityFromMemory(src, id)) {
            break;
        }

        result.push_back(id);
        src += entitySize;
        remaining -= entitySize;
    }

    return result;
}

bool ZeroCopyMemoryMapped::writeEntityDirect(EntityId id, uint64_t offset) {
    if (!isMapped() || worldModel_ == nullptr) {
        return false;
    }

    if (offset + sizeof(MemoryMappedEntity) > mappedSize_) {
        return false;
    }

    void* dest = static_cast<uint8_t*>(mappedAddress_) + offset;
    return writeEntityToMemory(id, dest);
}

bool ZeroCopyMemoryMapped::readEntityDirect(EntityId& outId, uint64_t offset) {
    if (!isMapped() || worldModel_ == nullptr) {
        return false;
    }

    if (offset + sizeof(MemoryMappedEntity) > mappedSize_) {
        return false;
    }

    void* src = static_cast<uint8_t*>(mappedAddress_) + offset;
    return readEntityFromMemory(src, outId);
}

void* ZeroCopyMemoryMapped::getMappedAddress() const {
    return mappedAddress_;
}

size_t ZeroCopyMemoryMapped::getMappedSize() const {
    return mappedSize_;
}

bool ZeroCopyMemoryMapped::isMapped() const {
    return mappedAddress_ != nullptr;
}

bool ZeroCopyMemoryMapped::flush() {
    if (!isMapped()) {
        return false;
    }

    return msync(mappedAddress_, mappedSize_, MS_SYNC) != -1;
}

bool ZeroCopyMemoryMapped::flushRange(uint64_t offset, size_t size) {
    if (!isMapped()) {
        return false;
    }

    if (offset + size > mappedSize_) {
        return false;
    }

    void* addr = static_cast<uint8_t*>(mappedAddress_) + offset;
    return msync(addr, size, MS_SYNC) != -1;
}

bool ZeroCopyMemoryMapped::writeEntityToMemory(const EntityId& id, void* dest) {
    MemoryMappedEntity entity;
    std::memset(&entity, 0, sizeof(MemoryMappedEntity));

    entity.id = id.id;

    EntityType type = worldModel_->getEntityType(id);
    entity.type = static_cast<uint8_t>(type);

    Transform transform;
    if (!worldModel_->getTransform(id, transform)) {
        return false;
    }

    entity.position[0] = transform.position.x;
    entity.position[1] = transform.position.y;
    entity.position[2] = transform.position.z;

    entity.rotation[0] = transform.rotation.x;
    entity.rotation[1] = transform.rotation.y;
    entity.rotation[2] = transform.rotation.z;
    entity.rotation[3] = transform.rotation.w;

    entity.scale[0] = transform.scale.x;
    entity.scale[1] = transform.scale.y;
    entity.scale[2] = transform.scale.z;

    BoundingBox bounds;
    bounds.min = transform.position - glm::vec3(0.5f);
    bounds.max = transform.position + glm::vec3(0.5f);

    entity.boundsMin[0] = bounds.min.x;
    entity.boundsMin[1] = bounds.min.y;
    entity.boundsMin[2] = bounds.min.z;

    entity.boundsMax[0] = bounds.max.x;
    entity.boundsMax[1] = bounds.max.y;
    entity.boundsMax[2] = bounds.max.z;

    std::memcpy(dest, &entity, sizeof(MemoryMappedEntity));
    return true;
}

bool ZeroCopyMemoryMapped::readEntityFromMemory(const void* src, EntityId& outId) {
    const MemoryMappedEntity* entity = static_cast<const MemoryMappedEntity*>(src);
    
    if (entity->id == 0) {
        return false;
    }

    Transform transform;
    transform.position.x = entity->position[0];
    transform.position.y = entity->position[1];
    transform.position.z = entity->position[2];

    transform.rotation.x = entity->rotation[0];
    transform.rotation.y = entity->rotation[1];
    transform.rotation.z = entity->rotation[2];
    transform.rotation.w = entity->rotation[3];

    transform.scale.x = entity->scale[0];
    transform.scale.y = entity->scale[1];
    transform.scale.z = entity->scale[2];

    BoundingBox bounds;
    bounds.min.x = entity->boundsMin[0];
    bounds.min.y = entity->boundsMin[1];
    bounds.min.z = entity->boundsMin[2];

    bounds.max.x = entity->boundsMax[0];
    bounds.max.y = entity->boundsMax[1];
    bounds.max.z = entity->boundsMax[2];

    EntityDescriptor descriptor;
    descriptor.name = "Loaded";
    descriptor.transform = transform;
    descriptor.bounds = bounds;

    outId = worldModel_->createEntity(descriptor);
    worldModel_->setEntityType(outId, static_cast<EntityType>(entity->type));

    return true;
}

uint64_t ZeroCopyMemoryMapped::calculateEntitySize(EntityId id) const {
    return sizeof(MemoryMappedEntity);
}

std::unique_ptr<IZeroCopy> ZeroCopyFactory::create(IWorldModel* worldModel) {
    return std::make_unique<ZeroCopyMemoryMapped>(worldModel);
}

std::unique_ptr<IZeroCopy> ZeroCopyFactory::createShared(IWorldModel* worldModel,
                                                         const std::string& filename) {
    auto zc = std::make_unique<ZeroCopyMemoryMapped>(worldModel);
    if (!zc->mapFile(filename)) {
        return nullptr;
    }
    return zc;
}

}
