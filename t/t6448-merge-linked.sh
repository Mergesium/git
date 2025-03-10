#!/bin/sh
#
# Copyright (c) 2022 Radu Hociung
#

if [ "x${GIT_SEQUENCE_EDITOR}" != 'x' ] ; then
	# echo GIT_SEQUENCE_EDITOR ARGS: $@
	# sed -i 's/^merge /merge --link=testremote /' "$1"
	# cat "$1"
	exit 0
fi

test_description='Merge linked history'
GIT_TEST_DEFAULT_INITIAL_BRANCH_NAME=main
export GIT_TEST_DEFAULT_INITIAL_BRANCH_NAME
GIT_TEST_CHECK_CACHE_TREE=false

. ./test-lib.sh

test_replaced_commits() {
	git log --graph --no-first-parent --decorate --format="%C(auto)%h  (%an)  %s%d" >out
	cat out &&
	test_cmp expect out
}

test_unreplaced_commits() {
	git --no-replace-objects log --graph --no-first-parent --decorate --format="%C(auto)%h  (%an)  %s%d" >out &&
	cat out &&
	test_cmp expect out
}

test_expect_success setup '

	git config maintenance.auto false &&

	git remote add testremote https://void.example.com/main.git &&

	GIT_AUTHOR_NAME="Me" &&
	test_commit my-start my-README "This branch contains my work" &&
	git checkout --orphan other &&

	GIT_AUTHOR_NAME="Someone Else" &&
	git add my-README &&
	git commit -m "beginning of other work" &&
	test_commit other-start other-README "This branch contains someone else'\''s work" &&
	test_commit other-1 other-file 1 &&
	test_commit other-2 other-file 2 &&
	test_commit other-3 other-file 3 &&
	test_commit other-4 other-file 4 &&
	test_commit other-5 other-file 5 &&

	git checkout $GIT_TEST_DEFAULT_INITIAL_BRANCH_NAME &&

	GIT_AUTHOR_NAME="Me" &&
	test_commit my-1 my-file 1 &&

	cat >expect <<-\EOF &&
		* 63186fc  (Me)  my-1 (HEAD -> main, tag: my-1)
		* bbd33d1  (Me)  my-start (tag: my-start)
		* 2e5e195  (Someone Else)  other-5 (tag: other-5, other)
		* 51e8ff6  (Someone Else)  other-4 (tag: other-4)
		* e4306dc  (Someone Else)  other-3 (tag: other-3)
		* 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* 0756e08  (Someone Else)  other-1 (tag: other-1)
		* d471b8a  (Someone Else)  other-start (tag: other-start)
		* a9ade92  (Someone Else)  beginning of other work
	EOF

	git log --graph --no-first-parent --all --decorate --format="%C(auto)%h  (%an)  %s%d" >out &&
	test_cmp expect out
'
# ST = Semantic and textual conflict
# sT = undetectable semantic conflict, and clear textual conflict
# T = Textual conflict only
# S = Semantic conflict only
# A = Alice, B = Bob, C = Charlie

test_expect_success 'first plain merge should fail because unrelated history' '

	test_expect_code 1 git merge other-2
'

test_expect_success 'link argument checked to exist' '

	test_expect_code 128 git merge -s guided -X link --no-commit other-2
'

test_expect_success 'first plain merge linked with --no-commit' '

	git checkout -b main-no-commit my-1 &&
	git merge -s guided --link=testremote --no-commit other-2 &&
	cat .git/MERGE_MSG &&
	git commit --no-edit
'

test_expect_success 'merge --no-commit: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   b9c2315  (Me)  Merge tag '\''other-2'\'' into main-no-commit (HEAD -> main-no-commit)
		|\  
		| * 6f8b72f  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success 'merge --no-commit: replacement commits are correct' '

	cat >expect <<-\EOF &&
		*   b9c2315  (Me)  Merge tag '\''other-2'\'' into main-no-commit (HEAD -> main-no-commit)
		|\  
		| * 6f8b72f  (Someone Else)  other-2 (replaced)
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success 'first plain merge linked with --commit' '

	git checkout -b main-commit my-1 &&
	git merge -s guided --commit --link=testremote other-2 &&
	git branch main-linked-1
'


test_expect_success 'merge --commit: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (HEAD -> main-commit, main-linked-1)
		|\  
		| * 6f8b72f  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success 'merge --commit: replacement commits are correct' '

	cat >expect <<-\EOF &&
		*   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (HEAD -> main-commit, main-linked-1)
		|\  
		| * 6f8b72f  (Someone Else)  other-2 (replaced)
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success 'Second plain update merge linked with --commit' '

	git checkout main-commit &&
	git merge -s guided --commit other-4 &&
	git branch main-linked-2
'

test_expect_success '2nd merge --commit: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   5fb5c7f  (Me)  Merge tag '\''other-4'\'' into main-commit (HEAD -> main-commit, main-linked-2)
		|\  
		| * 10d4ee2  (Someone Else)  History-Link: 51e8ff6
		*   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (main-linked-1)
		|\  
		| * 6f8b72f  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success '2nd merge --commit: replacement commits are correct' '

	cat >expect <<-\EOF &&
		*   5fb5c7f  (Me)  Merge tag '\''other-4'\'' into main-commit (HEAD -> main-commit, main-linked-2)
		|\  
		| * 10d4ee2  (Someone Else)  other-4 (replaced)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (main-linked-1)
		|\ \  
		| * | 6f8b72f  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'


test_expect_success 'Second merge joined with --commit' '

	git checkout -b main-joined-commit main-linked-1 &&
	git merge -s guided --commit --allow-unrelated-histories other-4
'

test_expect_success '2nd joining merge --commit: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   f277320  (Me)  Merge tag '\''other-4'\'' into main-joined-commit (HEAD -> main-joined-commit)
		|\  
		| * 51e8ff6  (Someone Else)  other-4 (tag: other-4)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		*   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (main-linked-1)
		|\  
		| * 6f8b72f  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success '2nd joining merge --commit: replacement commits are correct' '

	cat >expect <<-\EOF &&
		*   f277320  (Me)  Merge tag '\''other-4'\'' into main-joined-commit (HEAD -> main-joined-commit)
		|\  
		| * 51e8ff6  (Someone Else)  other-4 (tag: other-4)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   d60b575  (Me)  Merge tag '\''other-2'\'' into main-commit (main-linked-1)
		|\ \  
		| * | 6f8b72f  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success 'setup rebase' '
	git checkout -b main-rebase my-1 &&
	git merge -s ort --allow-unrelated-histories other-2 &&
	git merge -s ort --allow-unrelated-histories other-4 &&
	test_commit my 2 my-file 2
'

test_expect_success 'rebase into linked history' '

	GIT_SEQUENCE_EDITOR=true git rebase -Y link=testremote --interactive my-1
'

test_expect_success 'rebased with link: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		* 19b94b7  (Me)  my (HEAD -> main-rebase)
		*   d43a7ea  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  History-Link: 51e8ff6
		*   8306d85  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\  
		| * e6f7c3c  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success 'rebased with link: replaced commits are correct' '

	cat >expect <<-\EOF &&
		* 19b94b7  (Me)  my (HEAD -> main-rebase)
		*   d43a7ea  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  other-4 (replaced)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   8306d85  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\ \  
		| * | e6f7c3c  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success '2nd rebase preserves links' '

	test_tick &&
	GIT_SEQUENCE_EDITOR=true git rebase --interactive my-1
'

test_expect_success 'rebased without link: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		* 53134de  (Me)  my (HEAD -> main-rebase)
		*   0c1edb0  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  History-Link: 51e8ff6
		*   97b4e29  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\  
		| * e6f7c3c  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success 'rebased without link: replaced commits are correct' '

	cat >expect <<-\EOF &&
		* 53134de  (Me)  my (HEAD -> main-rebase)
		*   0c1edb0  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  other-4 (replaced)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   97b4e29  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\ \  
		| * | e6f7c3c  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success '3rd rebase with link preserves existing links' '

	test_tick &&
	GIT_SEQUENCE_EDITOR=true git rebase -Y link=testremote --interactive my-1
'

test_expect_success '3rd rebase w/link: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		* 1f6ae89  (Me)  my (HEAD -> main-rebase)
		*   41e9a0a  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  History-Link: 51e8ff6
		*   cff07bd  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\  
		| * e6f7c3c  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success '3rd rebase w/link: replaced commits are correct' '

	cat >expect <<-\EOF &&
		* 1f6ae89  (Me)  my (HEAD -> main-rebase)
		*   41e9a0a  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 718df36  (Someone Else)  other-4 (replaced)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   cff07bd  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\ \  
		| * | e6f7c3c  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success '4th rebase changes link URL' '

	git remote add testremote-alt https://void.example.com/alt.git &&

	test_tick &&
	GIT_SEQUENCE_EDITOR=true git rebase -Y link=testremote-alt --interactive my-1
'

test_expect_success '4th rebase w/re-link: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		* 4bfc68c  (Me)  my (HEAD -> main-rebase)
		*   99dfcf1  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * b06adbc  (Someone Else)  History-Link: 51e8ff6
		*   1511805  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\  
		| * a4fa538  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success '4th rebase w/re-link: replaced commits are correct' '

	cat >expect <<-\EOF &&
		* 4bfc68c  (Me)  my (HEAD -> main-rebase)
		*   99dfcf1  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * b06adbc  (Someone Else)  other-4 (replaced)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		* |   1511805  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\ \  
		| * | a4fa538  (Someone Else)  other-2 (replaced)
		| |/  
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_replaced_commits
'

test_expect_success '5th rebase re-joins history' '
	test_tick &&
	GIT_SEQUENCE_EDITOR=true git rebase -Y no-link --interactive my-1
'

test_expect_success '5th rebase w/rejoin: unreplaced commits are correct' '
	cat >expect <<-\EOF &&
		* 214e41b  (Me)  my (HEAD -> main-rebase)
		*   e668cf4  (Me)  Merge tag '\''other-4'\'' into main-rebase
		|\  
		| * 51e8ff6  (Someone Else)  other-4 (tag: other-4)
		| * e4306dc  (Someone Else)  other-3 (tag: other-3)
		* | ee7f92b  (Me)  Merge tag '\''other-2'\'' into main-rebase
		|\| 
		| * 2a39b12  (Someone Else)  other-2 (tag: other-2)
		| * 0756e08  (Someone Else)  other-1 (tag: other-1)
		| * d471b8a  (Someone Else)  other-start (tag: other-start)
		| * a9ade92  (Someone Else)  beginning of other work
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success 'second merge with default link' '

	git checkout -b main-def-link my-1 &&
	git merge -s guided --link --commit other-2
'

test_expect_success 'merge --no-commit: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   a6b6bd6  (Me)  Merge tag '\''other-2'\'' into main-def-link (HEAD -> main-def-link)
		|\  
		| * 8cfaa08  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_expect_success '2nd merge updated' '

	git merge -s guided --commit other-4
'

test_expect_success '4th merge udpated: unreplaced commits are correct' '

	cat >expect <<-\EOF &&
		*   6787674  (Me)  Merge tag '\''other-4'\'' into main-def-link (HEAD -> main-def-link)
		|\  
		| * 043c792  (Someone Else)  History-Link: 51e8ff6
		*   a6b6bd6  (Me)  Merge tag '\''other-2'\'' into main-def-link
		|\  
		| * 8cfaa08  (Someone Else)  History-Link: 2a39b12
		* 63186fc  (Me)  my-1 (tag: my-1, main)
		* bbd33d1  (Me)  my-start (tag: my-start)
	EOF

	test_unreplaced_commits
'

test_done

