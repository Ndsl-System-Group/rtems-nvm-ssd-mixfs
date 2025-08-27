#pragma once

#include "node/inode.h"
#include "nvm_allocator/nvm_allocator.h"

int MixfsCreateRootDir(NvmAllocator* nvm_allcoator, mixfs_ino* root_dino_out);