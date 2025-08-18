#include <rtems.h>
#include <errno.h>

#include "dhashtable_chain.h"
#include "hashtable.h"
#include "nvm_malloc/NvmAllocator.h"


// //创建一个hash表
// int hashtable_chain_add_ht(ht_chain_node_t** head){
//     if(!(*head)){
//         ht_chain_node_t* ht_ptr = ( ht_chain_node_t* )nvm_malloc(sizeof(ht_chain_node_t));
//         if(ht_ptr == NULL){
//             return EIO;
//         }
//         memset(ht_ptr, 0, sizeof(ht_chain_node_t));
//         ht_ptr->next = NULL;
//         *head = ht_ptr;
//         create_hashtable(&ht_ptr->extra_hashtable);
//         return 0;
//     }

//     ht_chain_node_t* temp = *head;
//     while(temp!=NULL && temp->next!=NULL){
//         temp = temp->next;
//     }

//     ht_chain_node_t* ht_node_ptr = ( ht_chain_node_t* )nvm_malloc(sizeof(ht_chain_node_t));
//     if(ht_node_ptr == NULL){
//         return EIO;
//     }

//     memset(ht_node_ptr, 0, sizeof(ht_chain_node_t));
//     ht_node_ptr->next = NULL;
//     create_hashtable(&ht_node_ptr->extra_hashtable);
//     temp->next = ht_node_ptr;
//     return 0;
// }


// 在hash表节点里面查找
mixfs_ino hashtable_chain_node_find_ino(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    uint32_t         in_doff, 
    uint32_t*        out_doff 
){
    if(!node_ptr){
        return EMPTY_INO;
    }

    mixfs_ino ret = find(&node_ptr->extra_hashtable, name, out_doff);
    if(ret == EMPTY_INO || ret == DELETED_INO){
        return EMPTY_INO;
    }

    if(out_doff)
        *out_doff += in_doff;
    return ret;
}

// 在hash表节点里面插入一个目录项
int hashtable_chain_node_insert_entry(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    size_t           namelen, 
    mixfs_ino        ino, 
    uint16_t         file_type 
){
    if(!node_ptr){
        return EINVAL;
    }

    int ret = insert(&node_ptr->extra_hashtable, name, namelen, ino, file_type);
    return ret;
}

// 创建一个扩展的hash表节点
ht_chain_node_t* hashtable_chain_create_ht(){
    ht_chain_node_t* ht_node_ptr = ( ht_chain_node_t* )nvm_malloc(sizeof(ht_chain_node_t));
    if(ht_node_ptr == NULL){
        printf("hashtable_chain_create_ht: ht_node_ptr is NULL\n");
        return NULL;
    }

    memset(ht_node_ptr, 0, sizeof(ht_chain_node_t));
    ht_node_ptr->next = NULL;
    create_hashtable(&ht_node_ptr->extra_hashtable);
    return ht_node_ptr;
}

//释放所有hash表
void hashtable_chain_free(ht_chain_node_t** head){
    if(*head == NULL){
        return;
    }

    ht_chain_node_t* ptr = *head;
    while (ptr) {
        ht_chain_node_t* temp = ptr;
        ptr = ptr->next;
        nvm_free(temp);
    }

    *head = NULL;
}

// 在整个额外的hash表链表里面查找
mixfs_ino hashtable_chain_find_ino(
    ht_chain_node_t* head, 
    const char*      name, 
    uint32_t*        entry_off 
){
    if(!head){
        return EMPTY_INO;
    }

    //因为我的dinode里面本身就有 MAX_HASH_TABLE_SIZE 条目录项的了，所以起始地址应该是从 MAX_HASH_TABLE_SIZE 开始
    uint32_t doff = MAX_HASH_TABLE_SIZE; 
    mixfs_ino ret = EMPTY_INO;
    while (head && ret == EMPTY_INO)
    {
        ret = hashtable_chain_node_find_ino(head, name, doff, entry_off);
        if(ret != EMPTY_INO && ret != DELETED_INO){ //找到了
            return ret;
        }
        doff += MAX_HASH_TABLE_SIZE;
        head = head->next;
    }

    return EMPTY_INO;
}


// 在整个额外的hash表链表里面新增一个目录项。新增之前需先find有无这个条目
int hashtable_chain_insert_entry(
    ht_chain_node_t** head, 
    const char*       name, 
    size_t            namelen, 
    mixfs_ino         ino, 
    uint16_t          file_type 
){
    if (ino == EMPTY_INO || ino == DELETED_INO) {
        return EINVAL; // Invalid inode number to insert
    }

    int ret = 0;
    if(!(*head)){  //当前还没有添加额外的hash表节点，那么分配一个
       ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
       if(!ht_ptr){ //出错了
            return EIO;
        }
        *head = ht_ptr;
        ret = hashtable_chain_node_insert_entry(ht_ptr, name,namelen, ino, file_type);
        return ret;
    }

    //查询当前的目录是否已经存在这个文件的目录项：
    uint32_t entry_off;
    mixfs_ino e_ino = hashtable_chain_find_ino(*head, name, &entry_off);
    if(e_ino != EMPTY_INO && ino != DELETED_INO){
        return EEXIST;
    }

    ht_chain_node_t* pre = NULL;    //当前节点的前一个节点
    ht_chain_node_t* ptr = *head;    //当前遍历的节点
    while (ptr)
    {
        ret = hashtable_chain_node_insert_entry(ptr, name,namelen, ino, file_type);
        if(!ret){   // insert成功
            return 0;
        }
        else if (ret != ENOSPC){   //出错返回
            return ret;
        }

        pre = ptr;
        ptr = ptr->next;
    }
    
    // 所有的hash表节点都使用完了，重新创建一个hash表节点
    ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
    if(!ht_ptr){ //出错了
        return EIO;
    }
    pre->next = ht_ptr;
    ret = hashtable_chain_node_insert_entry(ht_ptr, name,namelen, ino, file_type);
    return ret;
}

// 在整个额外的hash表链表里面按key删除
int hashtable_chain_del_key(ht_chain_node_t** head, const char *name){
    if(!head || !(*head)){
        return EINVAL;
    }

    ht_chain_node_t* ptr = *head;    //当前遍历的节点
    ht_chain_node_t* pre = NULL;    //当前节点的前一个节点
    int ret = 0 ;
    while(ptr){
        ret = delete_key(&ptr->extra_hashtable, name);
        if(!ret){   // 成功删除一个目录项
            if(!hashtable_get_entry_count(&ptr->extra_hashtable)){  //hash表为空
                ht_chain_node_t* temp = ptr;
                if(pre){    // 该hash表在中间节点
                    pre->next = ptr->next;
                    ptr = ptr->next;
                    nvm_free(temp);
                }
                else{   // 该hash表在第一个节点
                    *head = ptr -> next;
                    nvm_free(temp);
                }
            }
            return ret;
        }
        else{
            //否则返回的是 ENOENT ，继续往后面的hash表删除
            pre = ptr;
            ptr = ptr->next;
        }
    }

    return ENOENT;
}

// 在整个额外的hash表链表里面按偏移删除
int hashtable_chain_del_by_off(ht_chain_node_t** head, uint32_t entry_off){
   if(!head){
        return EINVAL;
    }

    if(!(*head)){
      return ENOENT;
    }

    int ret = 0;
    ht_chain_node_t* ptr = *head;
    ht_chain_node_t* pre = NULL;
    while(ptr && entry_off >= MAX_HASH_TABLE_SIZE){
        pre = ptr;
        ptr = ptr->next;
        entry_off -= MAX_HASH_TABLE_SIZE;
    }

    if(!ptr) return ENOENT;
    ret = delete_by_off(&ptr->extra_hashtable, entry_off);
    if(!ret){   //成功删除
        if(!hashtable_get_entry_count(&ptr->extra_hashtable)){   //hash表为空
            if(pre){    // 该hash表在中间节点
                pre->next = ptr->next;
                nvm_free(ptr);
            }
            else{   // 该hash表在第一个节点
                *head = ptr->next;
                nvm_free(ptr);
            }
        }
        return ret;
    }

    return ret;
}

int hashtable_chain_update(
    ht_chain_node_t* head, 
    const char*      name, 
    mixfs_ino        new_ino, 
    uint16_t         file_type 
){
    if(!head){
        return EINVAL;
    }

    int ret = 0;
    ht_chain_node_t* ptr = head;
    while (ptr)
    {
        uint32_t entry_off;
        mixfs_ino ino = find(&ptr->extra_hashtable, name, &entry_off);
        if(ino != EMPTY_INO && ino != DELETED_INO){     // 在当前节点查找到了
            ret = update(&ptr->extra_hashtable, name, new_ino, file_type);
            return ret;
        }
        ptr = ptr->next;
    }
    
    return ENOENT;  //到最后也没有找到
}


// 获得 entry_off 对应的扩展hash表, 并返回在该hash表里面的偏移
ht_chain_node_t* hashtable_chain_get_ht_node(ht_chain_node_t* head, uint32_t* entry_off){
    if (!head || !entry_off) {
        return NULL;  // 边界检查
    }
    
    ht_chain_node_t* ptr = head;
    ht_chain_node_t* pre = NULL;

    if (*entry_off < MAX_HASH_TABLE_SIZE) {
        return ptr;
    }

    while(ptr && (*entry_off) >= MAX_HASH_TABLE_SIZE){
        pre = ptr;
        ptr = ptr->next;
        *entry_off -= MAX_HASH_TABLE_SIZE;
    }

    return pre->next;
}