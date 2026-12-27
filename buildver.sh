#!/bin/sh

CURDIR=$(dirname "$0")
# .git is a file in a worktree
if [ -e "$CURDIR/.git" ]; then
	cd "$CURDIR"
	git describe --tags | tr -d '\n'
fi
