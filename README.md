This project explores the internal workings of Database Management Systems (DBMS), focusing on block-level and record-level management. It demonstrates how indexes can improve DBMS performance through Extendible Hashing.

The implementation includes functions for creating and managing hash files, inserting and printing records, and generating hash statistics. It is built on top of a Block File (BF) layer, which manages disk blocks in memory and supports LRU and MRU replacement policies.

Records follow a fixed structure, and proper handling of blocks (unpinning and marking dirty) is required to ensure correct operation. The project comes with sample main files, headers, libraries, and a Makefile for easy compilation.
