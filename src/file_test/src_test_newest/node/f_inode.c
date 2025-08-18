#include"node/f_inode.h"

static void mixfs_init_finode(mixfs_finode_t* finode_ptr, uint16_t mode){
  memset(finode_ptr, 0, sizeof(mixfs_finode_t));
  finode_ptr->inode_head.mode = mode;

  finode_ptr->inode_head.links = 1; 
  finode_ptr->inode_head.reference_count = 0;
  finode_ptr->inode_head.std_uid = geteuid();  //imfs使用getuid()，rfs使用geteuid ()
  finode_ptr->inode_head.std_gid = getegid();  //imfs使用getgid()，rfs使用getegid ()
  finode_ptr->inode_head.size = F_INODE_SIZE;  //TODO:待定

  //获取当前时间
   mixfs_node_set_atime_ctime_mtime(&finode_ptr->inode_head);

  // TODO: finode的私有数据初始化。比如说mapping table，data buffer
  rtems_rfs_buffer_handle_open (fs, &handle->buffer);

}


static void mixfs_uinit_finode(mixfs_finode_t* finode_ptr, uint16_t mode){
    int rc = 0;

    /*
     * Free the ino number.
     */
    rc = rtems_rfs_inode_free (fs, handle->ino);
    if (rc > 0)
      return rc;

    mixfs_file_block_map map;

    /*
     * Free the blocks the inode may have attached.
     */
    rc = mixfs_file_block_map_open(fs, handle, &map);
    if (rc == 0)
    {
      int rrc;
      rrc = rtems_rfs_block_map_free_all (fs, &map);
      rc = rtems_rfs_block_map_close (fs, &map);
      if (rc > 0)
        rrc = rc;
      memset (handle->node, 0xff, RTEMS_RFS_INODE_SIZE);
      rtems_rfs_buffer_mark_dirty (&handle->buffer);
      /*
       * Do the release here to avoid the ctime field being set on a
       * close. Also if the loads is greater then one then other loads
       * active. Forcing the loads count to 0.
       */
      rc = rtems_rfs_buffer_handle_release (fs, &handle->buffer);
      handle->loads = 0;
      handle->node = NULL;
      /*
       * Return the first error and drop any that followed.
       */
      if (rrc > 0)
        rc = rrc;
    }
  return rc;
}