#include "mixfs_info.h"

#include <errno.h>
#include <stdio.h>

#include "const_def.h"
#include "mkfs_tools/sit.h"

// ****************************** Private API ******************************

// int BuildSsdFreeBlockManagerBySit(SsdFreeBlockManager*
// ssd_free_block_manager,
//                                   Sit* sit, NvmAccessor* nvm_accessor) {
//   if (ssd_free_block_manager == NULL || sit == NULL || nvm_accessor == NULL)
//   {
//     return -EINVAL;
//   }

//   BitMap* bit_map = OffsetToPTr(nvm_accessor, sit->bit_map_offset);
//   if (bit_map == NULL) {
//     return -EFAULT;
//   }

//   const uint64_t map_size = GetBitMapSize(bit_map);
//   if (map_size == 0) {
//     return 0;
//   }
//   const uint64_t word_count = (map_size + 63) / 64;

//   for (uint64_t word_index = 0; word_index < word_count; word_index++) {
//     uint64_t word = GetWord(bit_map, word_index);

//     if (word == ~0ULL) {  // 全1
//       continue;
//     }

//     uint64_t inverse_word = ~word;

//     if (word_index == word_count - 1 && (map_size % kBitsPerWord) != 0) {
//       int valid_bits = map_size % kBitsPerWord;
//       inverse_word &= (1ULL << valid_bits) - 1;
//     }

//     while (inverse_word != 0) {
//       int start_bit_in_word = __builtin_ctzll(inverse_word);  // 找到第一个1

//       const uint64_t interval_mask =
//           (inverse_word + (1ULL << start_bit_in_word)) ^ inverse_word;

//       int length = __builtin_popcountll(interval_mask);  // 计算掩码中1的个数

//       inverse_word &= ~interval_mask;

//       // TODO(): 按照逻辑来说已经不需要检查 start
//       uint64_t start = (word_index * kBitsPerWord) + start_bit_in_word;

//       FreeSsdBlock(ssd_free_block_manager, start, length);
//     }
//   }
// };

// ****************************** Public API ******************************

// TODO(): 错误处理
MixFsInfo* InitMixFsInfo(void* nvm_base_ptr,
                         void* ssd_base_ptr) {  // TODO(): 暂时传入指针
  MixFsInfo* mix_fs_info = calloc(1, kNvmBlockSize);
  if (mix_fs_info == NULL) {
    printf("Failed to allocate memory for MixFsInfo.\n");
    return NULL;
  }

  SuperBlock* super_block_ptr =
      (SuperBlock*)nvm_base_ptr;  // NOLINT(performance-no-int-to-ptr)

  mix_fs_info->super_block = super_block_ptr;
  mix_fs_info->device_id = 0;
  mix_fs_info->device = -1;

  SsdAccessor* ssd_accessor = InitSsdAccessor(ssd_base_ptr, kSsdLength);
  if (ssd_accessor == NULL) {
    printf("fail to init SsaAccessor\n");
    goto fail;
  }
  mix_fs_info->ssd_accessor = ssd_accessor;

  SsdFreeBlockManager* ssd_free_block_manager =
      InitSsdFreeBlockManager(kSsdLength / kSsdBlockSize);
  if (ssd_accessor == NULL) {
    printf("fail to init SsdFreeBlockManager\n");
    goto fail;
  }
  mix_fs_info->ssd_free_block_manager = ssd_free_block_manager;

  NodeManager* inode_manager = InitNodeManager();
  if (inode_manager == NULL) {
    printf("fail to init NodeManager\n");
    goto fail;
  }
  mix_fs_info->inode_manager = inode_manager;

  Ssa* ssa = InitSsa(NULL, mix_fs_info->super_block->ssd_total_blocks);
  if (ssa == NULL) {
    printf("fail to init Ssa\n");
    goto fail;
  }
  mix_fs_info->ssa = ssa;

  MixfsLockInit(mix_fs_info);

  rtems_chain_initialize_empty(mix_fs_info->buffers);
  rtems_chain_initialize_empty(mix_fs_info->file_shares);
  //mix_fs_info->lba_pbn_map = InitLbaPbnMap(TOTAL_TEST_BLOCKS);

  if (mix_fs_info->super_block->safety_info) {
    // TODO(): 从 SIT 构建 ssd_free_block_manager(扫描位图)
    // Sit* sit = OffsetToPTr(nvm_accessor,
    // mix_fs_info->super_block->sit_offset);
    // int ret = BuildSsdFreeBlockManagerBySit(ssd_free_block_manager, sit,
    //                                         nvm_accessor);
    // TODO(): 从 SSA 构建 ssa
  } else {
    // TODO(): 从 InodeSection --> SIT --> ssd_free_block_manager
    // InodeSection* inode_section = OffsetToPTr(nvm_accessor,
    // mix_fs_info->super_block->inode_section_offset);
    // TODO(): 从 InodeSection 构建 ssa
  }

  return mix_fs_info;

fail:
}

void MixfsLockInit(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to lock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_init(&this->lock, "mixfs_info_lock");
}

void MixfsLock(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to lock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_lock(&this->lock);
}

void MixfsUnlock(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to unlock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_unlock(&this->lock);
}
