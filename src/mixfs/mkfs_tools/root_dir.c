#include "root_dir.h"

int MixfsCreateRootDir(NvmAllocator* nvm_allcoator, mixfs_ino* root_dino_out) {
  mixfs_dinode_t* root_inode = NvmAlloc(nvm_allcoator, sizeof(mixfs_dinode_t));
  mixfs_inode_head_t* root_inode_head = MIXFS_GET_INODE_HEAD_PTR(root_inode);
  mixfs_ino root_dino = MIXFS_GET_DINO_FROM_PTR(root_inode);

  int ret = 0;

  ret = mixfs_fchomd(root_inode,
                     S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH);
  if (ret != 0) {
    fprintf(stderr, "Failed to mixfs_fchomd.\n");
    goto fail;
  }

  ret = add_entry(root_inode, root_dino, ".", strlen("."), S_IFDIR);
  if (ret == 0) {
    ret = add_entry(root_inode, root_dino, "..", strlen(".."), S_IFDIR);
  }
  if (ret) {
    fprintf(stderr, "Failed to add_entry.\n");
    goto fail;
  }

  mixfs_set_links(root_inode_head, 2);

  *root_dino_out = root_dino;
fail:
  return ret;
}