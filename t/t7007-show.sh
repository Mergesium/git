#!/bin/sh

test_description='git show'

. ./test-lib.sh

test_expect_success setup '
	echo hello world >foo &&
	H=$(git hash-object -w foo) &&
	git tag -a foo-tag -m "Tags $H" $H &&
	HH=$(expr "$H" : "\(..\)") &&
	H38=$(expr "$H" : "..\(.*\)") &&
	rm -f .git/objects/$HH/$H38
'

test_expect_success 'showing a tag that point at a missing object' '
	test_must_fail git --no-pager show foo-tag
'

test_expect_success 'set up a bit of history' '
	test_commit main1 &&
	test_commit main2 &&
	test_commit main3 &&
	git tag -m "annotated tag" annotated &&
	git checkout -b side HEAD^^ &&
	test_commit side2 &&
	test_commit side3 &&
	test_merge merge main3
'

test_expect_success 'showing two commits' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main2)
	commit $(git rev-parse main3)
	EOF
	git show main2 main3 >actual &&
	grep ^commit actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing a tree' '
	cat >expected <<-EOF &&
	tree main1:

	main1.t
	EOF
	git show main1: >actual &&
	test_cmp expected actual
'

test_expect_success 'showing two trees' '
	cat >expected <<-EOF &&
	tree main1^{tree}

	main1.t

	tree main2^{tree}

	main1.t
	main2.t
	EOF
	git show main1^{tree} main2^{tree} >actual &&
	test_cmp expected actual
'

test_expect_success 'showing a trees is not recursive' '
	git worktree add not-recursive main1 &&
	mkdir not-recursive/a &&
	test_commit -C not-recursive a/file &&
	cat >expected <<-EOF &&
	tree HEAD^{tree}

	a/
	main1.t
	EOF
	git -C not-recursive show HEAD^{tree} >actual &&
	test_cmp expected actual
'

test_expect_success 'showing a range walks (linear)' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main3)
	commit $(git rev-parse main2)
	EOF
	git show main1..main3 >actual &&
	grep ^commit actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing a range walks (Y shape, ^ first)' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main3)
	commit $(git rev-parse main2)
	EOF
	git show ^side3 main3 >actual &&
	grep ^commit actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing a range walks (Y shape, ^ last)' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main3)
	commit $(git rev-parse main2)
	EOF
	git show main3 ^side3 >actual &&
	grep ^commit actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing with -N walks' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main3)
	commit $(git rev-parse main2)
	EOF
	git show -2 main3 >actual &&
	grep ^commit actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing annotated tag' '
	cat >expect <<-EOF &&
	tag annotated
	commit $(git rev-parse annotated^{commit})
	EOF
	git show annotated >actual &&
	grep -E "^(commit|tag)" actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing annotated tag plus commit' '
	cat >expect <<-EOF &&
	tag annotated
	commit $(git rev-parse annotated^{commit})
	commit $(git rev-parse side3)
	EOF
	git show annotated side3 >actual &&
	grep -E "^(commit|tag)" actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success 'showing range' '
	cat >expect <<-EOF &&
	commit $(git rev-parse main3)
	commit $(git rev-parse main2)
	EOF
	git show ^side3 annotated >actual &&
	grep -E "^(commit|tag)" actual >actual.filtered &&
	test_cmp expect actual.filtered
'

test_expect_success '-s suppresses diff' '
	cat >expect <<-\EOF &&
	merge
	main3
	EOF
	git show -s --format=%s merge main3 >actual &&
	test_cmp expect actual
'

test_expect_success '--quiet suppresses diff' '
	echo main3 >expect &&
	git show --quiet --format=%s main3 >actual &&
	test_cmp expect actual
'

test_expect_success 'show --graph is forbidden' '
  test_must_fail git show --graph HEAD
'

test_expect_success 'does not cause unnecessary promise fill' '
	test_tick=1112912413 &&
	git init promisor &&
	cd promisor &&
	test_commit main1 &&
	echo $test_tick &&
	test_commit main2 &&
	mid=$(git rev-parse HEAD) &&
	test_commit main3 &&
	cd .. &&
	git clone promisor promised &&
	cd promised &&
	git config remote.origin.promisor true &&
	rm  .git/objects/a3/c9d20a8e982c99e327db976b77c69d84cd6397 &&
	git --no-pager show -s $mid 2>err &&
	test_must_be_empty err
'

test_expect_success 'show fetches only the necessary data from promisor' '

	test_tick=1112912413 &&
	git init --template="" --bare promisor &&
	git -C promisor config uploadpack.allowFilter true &&

	git init --template="" work &&
	cd work &&
	test_commit main1 &&
	test_commit main2 &&
	test_commit main2.1 &&
	test_commit main3.CA &&
	test_commit main3.1 &&
	test_commit main4.head &&

	git checkout -b branch1 main3.CA &&
	test_commit b1 &&
	test_commit b2 &&
	test_commit b3 &&

	git checkout -b feat1 main1 &&
	test_commit f1.1 &&
	test_commit f1.2 &&

	git checkout -b feat2 main2 &&
	test_commit f2.1 &&
	test_commit f2.2 &&

	git checkout branch1 &&
	git merge feat1 &&
	git merge feat2 &&

	git checkout master &&
	git merge branch1 &&

	git remote add promisor ../promisor &&
	git push promisor master &&

	cd .. &&
	git -c core.commitGraph=true clone --tags --no-single-branch --template="" --filter=tree:0 --no-local --no-checkout promisor fork &&
	cd fork &&
	git config core.commitGraph true &&
	git config log.mailcap false &&
	git commit-graph write &&
	rm .git/objects/pack/* &&
	# GIT_TRACE2_PERF=true
	find .git/ &&
	cat .git/packed-refs &&
	git branch remaster origin/master^ &&
	git branch rebranch origin/master^2 &&
	git symbolic-ref HEAD refs/heads/remaster &&
	rm -r .git/objects/pack &&
	git cat-file --batch-check --batch-all-objects --unordered > out &&

	cat >expect <<-EOF &&
		9761ba568ef378eca9279ef12ed8da4dd9f40257 commit 293
		d2759d5cba1813aa7d9870c8905601d7c195ca24 commit 293
		31129914933a37bc58e5d3060e8ab849b4c6b771 commit 214
		7ba76e7f3d0e7504835d8409492699682191761e commit 214
		0bbade5694894b977380357e6da545048c6d48e9 commit 214
		ae00b1614d10cdb56782c4c5198826fec9e303ad commit 220
		05035b1aee10a5a1f4c2fd6a749932ab2e4007e6 tree 377
		172a59ae04139ab40041f00d878b071c7b1885e0 tree 145
		6ff687aa5b5654a2f7bc6b7705e3dc3d1fc999fa tree 222
	EOF
	test_cmp expect out

	# TODO: git show master should also fetch just enough data from promisor
	# git --no-pager show master &&
	# git cat-file --batch-check --batch-all-objects --unordered > out &&
	# test_cmp expect out
'
test_done
