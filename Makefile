# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# Makefile — build, run, and test CWE check servers.
#
# Each CWE directory (cwe/0078, cwe/0079, ...) contains a main.c
# that compiles into an a.out binary.  Use the shell scripts in bin/
# for the primary workflow; this Makefile provides convenient aliases.
#
# Targets:
#   all            Build all checks via bin/build.sh.
#   build-<id>     Build a single check (e.g. make build-89 or make build-0089).
#   run-<id>       Build and run a check (e.g. make run-78 or make run-0078).
#   test-<id>      Run tests for a check (e.g. make test-79 or make test-0079).
#   clean          Remove all compiled binaries.
#
# Examples:
#   make                       # build all checks
#   make build-89              # build CWE-89 only
#   make run-0078              # build and run CWE-78
#   make test-79               # run tests for CWE-79
#   make clean                 # remove all binaries

.PHONY: all clean test

all:
	./bin/build.sh all

build-%:
	./bin/build.sh $*

run-%:
	./bin/run.sh $*

test: all
	@echo "Usage: make test-<id>  (e.g. make test-78)"

test-%:
	./bin/check.sh $*

clean:
	./bin/clean.sh
