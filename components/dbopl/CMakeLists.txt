# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The DOSBox OPL2/OPL3 emulator (dosbox/dbopl.cpp, GPL-2.0-or-later, The
# DOSBox Team) with a C interface (dbopl_c.h), for Prince of Persia's music on
# the Tanmatsu. Copied from tanmatsu-moo (components/dbopl, 6a7d09a), with
# dbopl_reset() added. dosbox/ and common/ are copied unchanged from libADLMIDI
# 117a2d7 (src/chips/dosbox/, src/chips/common/): see REUSE.toml.
#
# In place of SDLPoP's Nuked OPL3 (opl3.c), which takes 5 to 6 times as many
# instructions a sample (measured on the host with the game's own music).
idf_component_register(
    SRCS dbopl_c.cpp dosbox/dbopl.cpp
    INCLUDE_DIRS include
    PRIV_INCLUDE_DIRS .
    PRIV_REQUIRES heap
    LDFRAGMENTS linker.lf)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -w)
