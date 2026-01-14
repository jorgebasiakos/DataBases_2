#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>


#include "bf.h"
#include "hash_file.h"
#define MAX_OPEN_FILES 20

#define CALL_BF(call)       \
{                           \
  BF_ErrorCode code = call; \
  if (code != BF_OK) {         \
    BF_PrintError(code);    \
    return HP_ERROR;        \
  }                         \
}


HT_info* htInfo;


HT_ErrorCode HT_Init() {

  BF_Block* block;
  BF_Block_Init(&block);

  return HT_OK;

}

HT_ErrorCode HT_CreateIndex(const char *filename, int depth) {
  
  int fd1;
  BF_Block* block;

  BF_Block_Init(&block);  

  BF_ErrorCode code = BF_CreateFile(filename);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  code = BF_OpenFile(filename, &fd1);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  code = BF_AllocateBlock(fd1, block);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }  
  
  code = BF_GetBlock(fd1, 0, block); //fere to 1o block => pin
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  } 

  void* data;

  data = BF_Block_GetData(block);

  //arxikopoihsh main structure
  htInfo = malloc(sizeof(HT_info));

  htInfo->ht_depth = depth;
  htInfo->fd = fd1;
  htInfo->pointersToBuckets = (HT_Bucket**)malloc(pow(2, depth) * sizeof(HT_Bucket*));

  for(int i=0; i<pow(2, depth); i++){
    htInfo->pointersToBuckets[i] = malloc(sizeof(HT_Bucket));
    htInfo->pointersToBuckets[i]->local_depth = depth;
    //htInfo->pointersToBuckets[i]->total_entries = 0;

    for(int j=0; j<MAX_ENTRIES_PER_BUCKET; j++){
      htInfo->pointersToBuckets[i]->entries[j] = NULL;
    }
  }

  htInfo->last_entry_entered.position = -1;
  htInfo->last_entry_entered.block_id = -1;

  BF_Block_SetDirty(block);

  code = BF_UnpinBlock(block);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  BF_Block_Destroy(&block);  

  return HT_OK;
}

HT_ErrorCode HT_OpenIndex(const char* fileName, int* indexDesc){

  BF_Block *block;
  BF_Block_Init(&block);
  int blocks_num;
  
  BF_ErrorCode code = BF_OpenFile(fileName, indexDesc);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  code = BF_GetBlockCounter(*indexDesc, &blocks_num);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  if(blocks_num == 0) return HT_ERROR;

  code = BF_GetBlock(*indexDesc, 0, block);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }

  void* data;
  data = BF_Block_GetData(block);

  return HT_OK;
}

HT_ErrorCode HT_CloseFile(int indexDesc) {

  BF_ErrorCode code = BF_CloseFile(indexDesc);
  if (code != BF_OK) {         
    BF_PrintError(code);   
    return HT_ERROR;       
  }
  return HT_OK;
}

//helper function
void print(){
  for(int i=0; i<(int)pow(2,htInfo->ht_depth); i++){
    for(int k=0; k<MAX_ENTRIES_PER_BUCKET; k++){
      if(htInfo->pointersToBuckets[i]->entries[k] != NULL)
        printf("Hash:%d, Bucket pos: %d, BlockId: %d, original value: %d, position: %d\n", 
        i,
        k,
        htInfo->pointersToBuckets[i]->entries[k]->block_id, 
        htInfo->pointersToBuckets[i]->entries[k]->original_value, 
        htInfo->pointersToBuckets[i]->entries[k]->position);
    }
  }
}

//helper function
int Insert_Entry(Record record){
  BF_ErrorCode code;
  BF_Block* block;
  BF_Block_Init(&block);
  int go_to_block;
  int blocks_num;

  int hash = record.id & ((int)pow(2, htInfo->ht_depth) - 1); 
  printf("hash: %d\n", hash);

  for(int i=0; i<MAX_ENTRIES_PER_BUCKET; i++){
    if(htInfo->pointersToBuckets[hash]->entries[i] == NULL){
      if(htInfo->last_entry_entered.position < BF_BLOCK_SIZE/sizeof(Record) && htInfo->last_entry_entered.position != -1){
        //insert record in the last used block - we have space
        printf("Using exisitng block: %d\n", htInfo->last_entry_entered.block_id);
        code = BF_GetBlock(htInfo->fd, htInfo->last_entry_entered.block_id, block);
        if (code != BF_OK) { 
            BF_PrintError(code); 
            return -1;
        } 

        void* data = BF_Block_GetData(block);           
        //write record into block
        htInfo->last_entry_entered.position ++;
        memcpy(data + (htInfo->last_entry_entered.position * sizeof(Record)), &record, sizeof(Record));  
      }
      else{
        //Allocate new block
        code = BF_AllocateBlock(htInfo->fd, block);
        if (code != BF_OK) { 
            BF_PrintError(code); 
            return -1;
        }

        int new_block_num;
        code = BF_GetBlockCounter(htInfo->fd, &new_block_num);
        if (code != BF_OK) { 
            BF_PrintError(code); 
            return -1;
        }

        printf("Allocated new block: %d\n", new_block_num-1);

        void* data = BF_Block_GetData(block);           
        //write record into block
        htInfo->last_entry_entered.position = 0;
        htInfo->last_entry_entered.block_id = new_block_num -1;
        memcpy(data + (htInfo->last_entry_entered.position * sizeof(Record)), &record, sizeof(Record));       

      }
    
      htInfo->pointersToBuckets[hash]->entries[i] = (HT_Entry*)malloc(sizeof(HT_Entry));
      htInfo->pointersToBuckets[hash]->entries[i]->block_id = htInfo->last_entry_entered.block_id;
      htInfo->pointersToBuckets[hash]->entries[i]->position = htInfo->last_entry_entered.position;
      htInfo->pointersToBuckets[hash]->entries[i]->original_value = record.id;
      printf("Inserted id:%d at hash: %d, bucket pos: %d\n", record.id, hash, i);
      BF_Block_SetDirty(block);

      code = BF_UnpinBlock(block);
      if (code != BF_OK) { 
          BF_PrintError(code); 
          return -1;
      }  

      print();
      break;  
    }
  }
}


HT_ErrorCode HT_InsertEntry(int indexDesc, Record record) {

  int hash = record.id & ((int)pow(2, htInfo->ht_depth) - 1); 
  printf("hash: %d\n", hash);

  int total_entries_in_bucket = 0;
  for(int k=0; k<MAX_ENTRIES_PER_BUCKET; k++){
    if(htInfo->pointersToBuckets[hash]->entries[k] != NULL)
      total_entries_in_bucket++;
  }

  if(total_entries_in_bucket < MAX_ENTRIES_PER_BUCKET){
    //there is space for a new record
    int ret = Insert_Entry(record);
    if(ret == -1)
      return -1;
  }
  else{
    //no space found->we must break the buckets
    HT_Bucket *original_bucket = htInfo->pointersToBuckets[hash];

    if(htInfo->pointersToBuckets[hash]->local_depth == htInfo->ht_depth){
      printf("Increase depth\n");
      //if global depth == local depth
      int new_depth = htInfo->ht_depth + 1;
      printf("New global depth: %d\n", new_depth);

      //create new structure with increased depth
      HT_Bucket **temp_pointersToBuckets = (HT_Bucket**)malloc(pow(2, new_depth) * sizeof(HT_Bucket*));

      for(int i=0; i<pow(2, htInfo->ht_depth); i++){
        if(i == hash){
          //split only the bucket that was full
          printf("Breaking bucket with hash %d into two new buckets\n", hash);
          int new_hash1 = hash;
          int new_hash2 = hash | (int)pow(2, htInfo->ht_depth);
          printf("New hash pairs: %d, %d\n", new_hash1, new_hash2);
          temp_pointersToBuckets[new_hash1] = malloc(sizeof(HT_Bucket));
          temp_pointersToBuckets[new_hash2] = malloc(sizeof(HT_Bucket));
          temp_pointersToBuckets[new_hash1]->local_depth = new_depth;
          temp_pointersToBuckets[new_hash2]->local_depth = new_depth;
          for(int kk=0; kk<MAX_ENTRIES_PER_BUCKET; kk++){
            temp_pointersToBuckets[new_hash1]->entries[kk] = NULL;
            temp_pointersToBuckets[new_hash2]->entries[kk] = NULL;
          }

          for(int j=0; j<MAX_ENTRIES_PER_BUCKET; j++){
            HT_Entry* entry = htInfo->pointersToBuckets[i]->entries[j];

            int prev_hash = entry->original_value % (int)pow(2, htInfo->ht_depth); 
            int new_hash = entry->original_value % (int)pow(2, new_depth); 
            printf("prev hash: %d, new hash: %d\n", prev_hash, new_hash);

            for(int k=0; k < MAX_ENTRIES_PER_BUCKET; k++){
              if(temp_pointersToBuckets[new_hash]->entries[k] == NULL){
                temp_pointersToBuckets[new_hash]->entries[k] = entry;
                break;
              }
            }
          }
          free(htInfo->pointersToBuckets[i]);
        }
        else{
          //the other buckets will just be copied
          int new_hash1 = i;
          int new_hash2 = i | (int)pow(2, htInfo->ht_depth);
          printf("New hash pairs: %d, %d\n", new_hash1, new_hash2);
          temp_pointersToBuckets[new_hash1] = htInfo->pointersToBuckets[i];
          temp_pointersToBuckets[new_hash2] = htInfo->pointersToBuckets[i];
        }
      }

      free(htInfo->pointersToBuckets);
      htInfo->pointersToBuckets = temp_pointersToBuckets;
      htInfo->ht_depth = new_depth;

      //now insert new entry
      int ret = Insert_Entry(record);
      if(ret == -1)
        return -1;

    }
    else if(htInfo->pointersToBuckets[hash]->local_depth < htInfo->ht_depth){
      //split only the bucket that was full
      printf("Breaking bucket with hash %d into two new buckets\n", hash);
      int new_hash1 = hash;
      int new_hash2 = hash | (int)pow(2, htInfo->ht_depth-1);
      printf("New hash pairs: %d, %d\n", new_hash1, new_hash2);
      int previous_depth = htInfo->pointersToBuckets[hash]->local_depth;

      HT_Bucket *temp_pointerToBuckets1 = (HT_Bucket*)malloc(sizeof(HT_Bucket*));
      HT_Bucket *temp_pointerToBuckets2 = (HT_Bucket*)malloc(sizeof(HT_Bucket*));

      temp_pointerToBuckets1 = malloc(sizeof(HT_Bucket));
      temp_pointerToBuckets2 = malloc(sizeof(HT_Bucket));
      temp_pointerToBuckets1->local_depth = previous_depth+1;
      temp_pointerToBuckets2->local_depth = previous_depth+1;
      for(int kk=0; kk<MAX_ENTRIES_PER_BUCKET; kk++){
        temp_pointerToBuckets1->entries[kk] = NULL;
        temp_pointerToBuckets2->entries[kk] = NULL;
      }

      for(int j=0; j<MAX_ENTRIES_PER_BUCKET; j++){
        HT_Entry* entry = htInfo->pointersToBuckets[hash]->entries[j];

        int prev_hash = entry->original_value % (int)pow(2, previous_depth); 
        int new_hash = entry->original_value % (int)pow(2, previous_depth+1); 
        printf("prev hash: %d, new hash: %d\n", prev_hash, new_hash);

        for(int k=0; k < MAX_ENTRIES_PER_BUCKET; k++){
          if(new_hash1 == new_hash){
            if(temp_pointerToBuckets1->entries[k] == NULL){
              temp_pointerToBuckets1->entries[k] = entry;
              //temp_pointersToBuckets[new_hash]->total_entries++;
              break;
            }
          }
          else if(new_hash2 == new_hash){
            if(temp_pointerToBuckets2->entries[k] == NULL){
              temp_pointerToBuckets2->entries[k] = entry;
              //temp_pointersToBuckets[new_hash]->total_entries++;
              break;
            }
          }
        }
      }
      free(htInfo->pointersToBuckets[hash]);
      htInfo->pointersToBuckets[new_hash1] = temp_pointerToBuckets1;
      htInfo->pointersToBuckets[new_hash2] = temp_pointerToBuckets2;

      //now insert new entry
      int ret = Insert_Entry(record);
      if(ret == -1)
        return -1;
    }
    else{
      //error condition
      printf("error\n");
      return HT_ERROR;
    }
  }
  return HT_OK;
}

HT_ErrorCode HT_PrintAllEntries(int indexDesc, int* id) {

  BF_Block* block;
  BF_Block_Init(&block);
  int go_to_block;
  int blocks_num;
  BF_ErrorCode code;

  if(id == NULL){
    for(int j=0; j<((int)pow(2, htInfo->ht_depth)); j++){
      for(int i=0; i<MAX_ENTRIES_PER_BUCKET; i++){
        if(htInfo->pointersToBuckets[j]->entries[i] != NULL){
          int block_id = htInfo->pointersToBuckets[j]->entries[i]->block_id;
          int position = htInfo->pointersToBuckets[j]->entries[i]->position;

          code = BF_GetBlock(indexDesc, block_id, block);
          if (code != BF_OK) {         
            BF_PrintError(code);   
            return HT_ERROR;       
          }

          Record rec;
          void* data = BF_Block_GetData(block);
          memcpy(&rec, data +(position * sizeof(Record)), sizeof(Record));  

          printf("Record retieved:\n");
          printf("Id: %d\n", rec.id);
          printf("Name: %s %s\n", rec.name, rec.surname);
          if(rec.id == *id)
            printf("FOUND\n");
        }
      }
    }
  }
  else{
    int hash = *id & ((int)pow(2, htInfo->ht_depth)-1); 
    printf("Searching for id: %d (hash: %d)\n", *id, hash);

    for(int i=0; i<MAX_ENTRIES_PER_BUCKET; i++){
      if(htInfo->pointersToBuckets[hash]->entries[i] != NULL){
        int block_id = htInfo->pointersToBuckets[hash]->entries[i]->block_id;
        int position = htInfo->pointersToBuckets[hash]->entries[i]->position;

        code = BF_GetBlock(indexDesc, block_id, block);
        if (code != BF_OK) {         
          BF_PrintError(code);   
          return HT_ERROR;       
        }

        Record rec;
        void* data = BF_Block_GetData(block);
        memcpy(&rec, data +(position * sizeof(Record)), sizeof(Record));  

        printf("Record retieved:\n");
        printf("Id: %d\n", rec.id);
        printf("Name: %s %s\n", rec.name, rec.surname);
        if(rec.id == *id)
          printf("FOUND\n");
      }
    }
  }
  return HT_OK;
}

