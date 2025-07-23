#!/bin/bash
make
./bin/kernel MEMORIA_BASE_TLB 256 configs/cache.config