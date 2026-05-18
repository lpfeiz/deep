#pragma once

#include "WorldModelInterface.h"
#include <string>
#include <cstdint>

namespace WorldModel {

class IZeroCopy {
public:
    virtual ~IZeroCopy() = default;

    virtual bool mapFile(const std::string& filename) = 0;
    virtual bool unmapFile() = 0;

    virtual bool writeEntities(const std::vector<EntityId>& entityIds, 
                               uint64_t offset) = 0;
    virtual std::vector<EntityId> readEntities(uint64_t offset, 
                                               size_t count) = 0;

    virtual bool writeEntityDirect(EntityId id, uint64_t offset) = 0;
    virtual bool readEntityDirect(EntityId& outId, uint64_t offset) = 0;

    virtual void* getMappedAddress() const = 0;
    virtual size_t getMappedSize() const = 0;
    virtual bool isMapped() const = 0;

    virtual bool flush() = 0;
    virtual bool flushRange(uint64_t offset, size_t size) = 0;
};

class ZeroCopyFactory {
public:
    static std::unique_ptr<IZeroCopy> create(IWorldModel* worldModel);
    static std::unique_ptr<IZeroCopy> createShared(IWorldModel* worldModel,
                                                     const std::string& filename);
};

struct alignas(16) MemoryMappedEntity {
    uint64_t id;
    uint8_t type;
    uint8_t padding[7];
    float position[3];
    float rotation[4];
    float scale[3];
    float boundsMin[3];
    float boundsMax[3];
    uint32_t nameLength;
    uint8_t name[256];
};

class ZeroCopyMemoryMapped : public IZeroCopy {
private:
    IWorldModel* worldModel_;
    void* mappedAddress_;
    size_t mappedSize_;
    int fileDescriptor_;
    std::string filename_;

public:
    explicit ZeroCopyMemoryMapped(IWorldModel* worldModel);
    ~ZeroCopyMemoryMapped() override;

    bool mapFile(const std::string& filename) override;
    bool unmapFile() override;

    bool writeEntities(const std::vector<EntityId>& entityIds, 
                       uint64_t offset) override;
    std::vector<EntityId> readEntities(uint64_t offset, 
                                        size_t count) override;

    bool writeEntityDirect(EntityId id, uint64_t offset) override;
    bool readEntityDirect(EntityId& outId, uint64_t offset) override;

    void* getMappedAddress() const override;
    size_t getMappedSize() const override;
    bool isMapped() const override;

    bool flush() override;
    bool flushRange(uint64_t offset, size_t size) override;

private:
    bool writeEntityToMemory(const EntityId& id, void* dest);
    bool readEntityFromMemory(const void* src, EntityId& outId);
    uint64_t calculateEntitySize(EntityId id) const;
};

}
