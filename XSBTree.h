// Sorted binary tree in a fixed array (LS3DF.dll, game 1.2). Name and Add_r from LS3D's mangled names
// (XSBTree<TRISIDE2>::Add_r, ~XSBTree); member names and the file name are guesses. Items with the same key are
// kept in a ring (next), the tree only links the first one of each key. T needs an unsigned int key at its start.

#ifndef __XSBTREE_H
#define __XSBTREE_H

#include <stddef.h>

#ifndef GHIDRA_TYPES

template<class T>
class XSBTree{
public:
   struct _NODE{
      T data;
      _NODE *left;            //smaller keys
      _NODE *right;           //bigger keys
      _NODE *next;            //ring of the nodes with the same key
   };
protected:
   _NODE *nodes;              //+0x00, [max_nodes]; nodes[0] is the root
   _NODE *free_node;          //+0x04, next unused node
   unsigned int max_nodes;    //+0x08
   bool valid;                //+0x0c, false = out of memory
   T add_item;                //+0x10, item being added by Add_r
   unsigned char unknown_18[0x28 - 0x18];   //not used by the code decompiled so far
   int unknown_28;
   int unknown_2c;            //not used by the code decompiled so far; LS3DF's frame of I3D_occluder::Build
                              // has room for it (0x30 bytes, LS3D's XSBTree: 0x2c)

//----------------------------
// Add add_item below node; returns the item with the same key that it was added to, or NULL.
   T *Add_r(_NODE *node);
public:
   XSBTree(unsigned short num):
      valid(true)
   {
      nodes = new _NODE[num];
      if(!nodes)
         valid = false;
      max_nodes = num;
      free_node = nodes;
      unknown_28 = 0;
   }
                              //out-of-line copy: called by the unwind funclet of I3D_occluder::Build
// LS3DF 0x1003cae0
   ~XSBTree(){
      if(nodes)
         delete[] nodes;
   }
   bool IsValid() const{ return valid; }
   _NODE *Begin() const{ return nodes; }
   int Size() const{ return free_node - nodes; }

//----------------------------
// Add an item; returns the item with the same key that it was added to, or NULL.
   T *Add(const T &t){
      if(free_node == nodes){
         nodes->data = t;
         nodes->left = NULL;
         nodes->right = NULL;
         nodes->next = free_node;
         ++free_node;
         return NULL;
      }
      add_item = t;
      return Add_r(nodes);
   }
};

//----------------------------

// LS3DF 0x1003caf0
template<class T>
T *XSBTree<T>::Add_r(_NODE *node){
                              //while(true), not for(;;): other loop shape; the new leaf code is in both branches,
                              // a shared copy gives other code (docs/codegen.md)
   while(true){
      if(add_item.key == node->data.key){
                              //the same key: add the item at the end of the node's ring
         _NODE *last = node;
         while(last->next != node)
            last = last->next;
         last->next = free_node;
         free_node->data = add_item;
         free_node->left = nodes;   //as in LS3DF (not NULL; not used for nodes in a ring)
         free_node->right = NULL;
         free_node->next = node;
         ++free_node;
         return &node->data;
      }
      if(add_item.key < node->data.key){
         if(!node->left){
            node->left = free_node;
            free_node->data = add_item;
            free_node->left = NULL;
            free_node->right = NULL;
            free_node->next = free_node;
            ++free_node;
            return NULL;
         }
         node = node->left;
      }else{
         if(!node->right){
            node->right = free_node;
            free_node->data = add_item;
            free_node->left = NULL;
            free_node->right = NULL;
            free_node->next = free_node;
            ++free_node;
            return NULL;
         }
         node = node->right;
      }
   }
}

#endif   //!GHIDRA_TYPES

#endif
