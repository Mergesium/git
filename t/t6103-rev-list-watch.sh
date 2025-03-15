#!/bin/sh
#
# Copyright (c) 2005 Fredrik Kuivinen
#

# See https://lore.kernel.org/git/Pine.LNX.4.44.0504271254120.4678-100000@wax.eds.org/ for a
# nice description of what this is about.


test_description='Test criss-cross merge'
# TEST_NO_CREATE_REPO=true
. ./test-lib.sh


test_expect_success "SANDBOX prep" '
	test_tick=1648000000 &&
	test_tick &&

	test_write_lines A B C D > file &&
	git add file &&
	git commit -m "initial" &&

	test_write_lines A1 A2 B C D > file &&
	git commit -m "change A" file &&

	test_write_lines A1 A2 B1 B2 C D > file &&
	git commit -m "change B" file &&
	git tag B.1 &&

	test_write_lines A1 A2 B1 B2 C1 D > file &&
	git commit -m "change C" file &&

	test_write_lines A1 A2 B1 B3 C1 D > file &&
	git commit -m "change B" file &&
	git tag B.2 &&

	test_write_lines A1 A3 B1 B3 C1 D > file &&
	git commit -m "change A" file &&

	test_write_lines A1 A3 B1 B3 C2 D > file &&
	git commit -m "change C" file

'

test_expect_success "Sandbox Watch" '
	cat >expect <<-EOF &&
		$(git rev-parse B.2)
	EOF
	debug -d "gdbserver :9997" git rev-list --watch=B.1 HEAD >out &&
	test_cmp expect out
'

if false ; then
prep_strategies="ort guided"
test_set_prereq SANDBOX
for live in sandbox linux android git ; do
have_live $live || continue

for strategy in $prep_strategies ; do
	{
		workdir=$TRASH_DIRECTORY/$live/$strategy
		mkdir -p -- "$workdir" &&
		cd -- "$workdir" &&
		GIT_HOME="$workdir/.git" && export GIT_HOME &&
		case $live in
			sandbox) git init >/dev/null 2>&1
					git config maintenance.auto false
			;;
			linux) live_fetch linux v2.6.12-rc2
			;;
			android) live_fetch android ASB-2017-10-5_3.18-n-release
			;;
			git) live_fetch git v0.99
			;;
		esac
	}
	# >/dev/null 2>&1
	test_tick=1648000000
	test_tick

test_expect_success LIVE "($strategy) live $live prep" '
	git sparse-checkout set '\''/check-out-nothing'\'' &&
	git checkout master &&
	ls -l &&
	git log --oneline -2 --decorate &&
	case $live in
	linux)	test $(git rev-parse HEAD) = "1da177e4c3f41524e886b7f1b8a0c1fc7321cac2"
		;;
	android)	test $(git rev-parse HEAD) = "ff58ca028d69efd26dd1c6c9c1a97de07362d3c0"
		;;
	git)	test $(git rev-parse HEAD) = "a3eb250f996bf5e12376ec88622c4ccaabf20ea8"
		;;
	*) false
		;;
	esac
'
test_expect_success SANDBOX "sandbox prep" '
	true
'

test_expect_success LIVE "($livename/$strategy) prepare $live repository" '
	true
'

test_expect_success SANDBOX "($strategy) prepare repository" '
	true
'

done
if test_have_prereq SANDBOX ; then
		test_unset_prereq SANDBOX
		test_set_prereq LIVE
fi
done
fi
test_done
