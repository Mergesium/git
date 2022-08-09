#!/bin/sh


test_description='Test merge-graph'
# TEST_NO_CREATE_REPO=true
. ./test-lib.sh

graph() {
	git --no-pager commit-graph write --reachable
}

test_expect_success "SANDBOX prep" '
	test_tick=1648000000 &&
	test_tick
'

if true ; then
# prep_strategies="ort guided"
test_set_prereq LIVE
# for live in sandbox linux android git ; do
for live in linux-v2.6.20 ; do
mkdir -p "$live"
cd "$live"
have_live $live || continue

case $live in
	linux-v2.6.20) live_fetch $live v2.6.20
		;;
	linux) live_fetch $live v2.6.20
		;;
	*) cd ..
		continue;
esac


test_expect_success LIVE "Live $live prep" '
	git sparse-checkout set '\''/check-out-nothing'\'' &&
	git checkout master &&
	ls -l &&
	git log --oneline -2 --decorate &&
	case $live in
	linux-v2.6.20) test $(git rev-parse HEAD) = "62d0cfcb27cf755cebdc93ca95dabc83608007cd"
		;;
	linux)	test $(git rev-parse HEAD) = "62d0cfcb27cf755cebdc93ca95dabc83608007cd"
		;;
	android)	test $(git rev-parse HEAD) = "ff58ca028d69efd26dd1c6c9c1a97de07362d3c0"
		;;
	git)	test $(git rev-parse HEAD) = "a3eb250f996bf5e12376ec88622c4ccaabf20ea8"
		;;
	*) false
		;;
	esac &&
	#  GIT_TRACE2_PERF=true
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git --no-pager commit-graph write --reachable
	time git --no-pager commit-graph write --reachable
'

for do_usegraph in "true" "false" ; do
usegraph="-c core.commitGraph=$do_usegraph"
at=6e35c24b9f5

test_expect_success LIVE "($live/$at graph=$do_usegraph) purpose format" '
	f=purpose &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect <<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset

		Merge graph:
		    *   v2.6.20-rc5-57-g6e35c24b9f (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (This Commit)
		    |\  
		    | *   v2.6.20-rc5-26-ge47b207a5b (Jeff Garzik) Merge branch '\''master'\'' into upstream-fixes (Branch)
		    | |\  
		    | * | v2.6.20-rc5-25-gd344bff9c3 (Dale Farnsworth) mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		    | * | v2.6.20-rc5-24-g3196265e97 (Al Viro) s2io bogus memset
		    * | | v2.6.20-rc5-56-gd0f2948568 (Brian King) libata: Initialize qc->pad_len (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc5-38-gfe6ea1f7e5 (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    |\| 
		    | * v2.6.20-rc5-23-g184231bdb4 (Amit S. Kale) NetXen: Use pci_register_driver() instead of pci_module_init() in init_module (Merge Base)
		    |/  
		    * v2.6.20-rc5-12-g2596627c5c (Linus Torvalds) Merge branch '\''upstream-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/mfasheh/ocfs2 (Common Ancestor)
	EOF

	test_cmp expect out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) effect format" '
	f=effect &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect <<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset

		Merge graph:
		    *   v2.6.20-rc5-57-g6e35c24b9f (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (This Commit)
		    |\  
		    | *   v2.6.20-rc5-26-ge47b207a5b (Jeff Garzik) Merge branch '\''master'\'' into upstream-fixes (Branch, Trivial Backport #1 Merge)
		    | |\  
		    | * | v2.6.20-rc5-25-gd344bff9c3 (Dale Farnsworth) mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		    | * | v2.6.20-rc5-24-g3196265e97 (Al Viro) s2io bogus memset
		    * | | v2.6.20-rc5-56-gd0f2948568 (Brian King) libata: Initialize qc->pad_len (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc5-51-g419dd8378d (Oleg Nesterov) V4L/DVB (5123): Buf_qbuf: fix: videobuf_queue->stream corruption and lockup (Trivial Backport #1 Origin)
		    * | v2.6.20-rc5-38-gfe6ea1f7e5 (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    |\| 
		    | * v2.6.20-rc5-23-g184231bdb4 (Amit S. Kale) NetXen: Use pci_register_driver() instead of pci_module_init() in init_module (Merge Base)
		    |/  
		    * v2.6.20-rc5-12-g2596627c5c (Linus Torvalds) Merge branch '\''upstream-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/mfasheh/ocfs2 (Common Ancestor)
	EOF

	test_cmp expect out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) summary format" '
	f=summary &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset

		Merge graph:
		    *   v2.6.20-rc5-57-g6e35c24b9f (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (This Commit)
		    |\  
		    | *   v2.6.20-rc5-26-ge47b207a5b (Jeff Garzik) Merge branch '\''master'\'' into upstream-fixes (Branch, Trivial Backport #1 Merge)
		    | |\  
		    | * | v2.6.20-rc5-25-gd344bff9c3 (Dale Farnsworth) mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		    | * | v2.6.20-rc5-24-g3196265e97 (Al Viro) s2io bogus memset
		    * | | v2.6.20-rc5-56-gd0f2948568 (Brian King) libata: Initialize qc->pad_len (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc5-51-g419dd8378d (Oleg Nesterov) V4L/DVB (5123): Buf_qbuf: fix: videobuf_queue->stream corruption and lockup (Trivial Backport #1 Origin)
		    * | v2.6.20-rc5-38-gfe6ea1f7e5 (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (Initial Merge)
		    |\| 
		    | * v2.6.20-rc5-23-g184231bdb4 (Amit S. Kale) NetXen: Use pci_register_driver() instead of pci_module_init() in init_module (Merge Base, Alt Merge Base #1)
		    |/  
		    * v2.6.20-rc5-12-g2596627c5c (Linus Torvalds) Merge branch '\''upstream-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/mfasheh/ocfs2 (Common Ancestor)
	EOF

	test_cmp expect.$f out
'
# 3196265e97, 99ddcc7edb, should not appear
test_expect_success LIVE "($live/$at graph=$do_usegraph) diagnosis format" '
	f=diagnosis &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f<<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset
		
		Merge graph:
		    *   v2.6.20-rc5-57-g6e35c24b9f (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (This Commit)
		    |\  
		    | *   v2.6.20-rc5-26-ge47b207a5b (Jeff Garzik) Merge branch '\''master'\'' into upstream-fixes (Branch, Trivial Backport #1 Merge)
		    | |\  
		    * | | v2.6.20-rc5-56-gd0f2948568 (Brian King) libata: Initialize qc->pad_len (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc5-51-g419dd8378d (Oleg Nesterov) V4L/DVB (5123): Buf_qbuf: fix: videobuf_queue->stream corruption and lockup (Trivial Backport #1 Origin)
		    * | v2.6.20-rc5-38-gfe6ea1f7e5 (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (Initial Merge)
		    |\| 
		    | * v2.6.20-rc5-23-g184231bdb4 (Amit S. Kale) NetXen: Use pci_register_driver() instead of pci_module_init() in init_module (Merge Base, Alt Merge Base #1)
		    |/  
		    * v2.6.20-rc5-12-g2596627c5c (Linus Torvalds) Merge branch '\''upstream-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/mfasheh/ocfs2 (Common Ancestor)
	EOF

	test_cmp expect.$f out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) full format" '
	f=full &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect <<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset

		Merge graph:
		    *   v2.6.20-rc5-57-g6e35c24b9f (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (This Commit)
		    |\  
		    | *   v2.6.20-rc5-26-ge47b207a5b (Jeff Garzik) Merge branch '\''master'\'' into upstream-fixes (Branch, Trivial Backport #1 Merge)
		    | |\  
		    | * | v2.6.20-rc5-25-gd344bff9c3 (Dale Farnsworth) mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		    | * | v2.6.20-rc5-24-g3196265e97 (Al Viro) s2io bogus memset
		    * | | v2.6.20-rc5-56-gd0f2948568 (Brian King) libata: Initialize qc->pad_len (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc5-51-g419dd8378d (Oleg Nesterov) V4L/DVB (5123): Buf_qbuf: fix: videobuf_queue->stream corruption and lockup (Trivial Backport #1 Origin)
		    * | v2.6.20-rc5-38-gfe6ea1f7e5 (Linus Torvalds) Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6 (Initial Merge)
		    |\| 
		    | * v2.6.20-rc5-23-g184231bdb4 (Amit S. Kale) NetXen: Use pci_register_driver() instead of pci_module_init() in init_module (Merge Base, Alt Merge Base #1)
		    | * v2.6.20-rc5-22-g90f8b1d295 (Amit S. Kale) NetXen: Firmware check modifications
		    | * v2.6.20-rc5-21-g41b69c7051 (Thomas Klein) ehea: Fixed possible nullpointer access
		    | * v2.6.20-rc5-20-gbb3a6449c1 (Thomas Klein) ehea: Added logging off associated errors
		    | * v2.6.20-rc5-19-g7674a588e9 (Thomas Klein) ehea: Improved logging of permission issues
		    | * v2.6.20-rc5-18-g4e996b32e0 (Thomas Klein) ehea: New method to determine number of available ports
		    | * v2.6.20-rc5-17-ge919b5938b (Thomas Klein) ehea: Modified initial autoneg state determination
		    | * v2.6.20-rc5-16-g602e0d100d (Thomas Klein) ehea: Fixing firmware queue config issue
		    | * v2.6.20-rc5-15-g061bf3cdba (Thomas Klein) ehea: Fixed wrong dereferencation
		    | * v2.6.20-rc5-14-g9f6d55d084 (Kumar Gala) PHY: Export phy ethtool helpers
		    | * v2.6.20-rc5-13-gd08d283974 (Komuro) modify 3c589_cs to be SMP safe
		    |/  
		    * v2.6.20-rc5-12-g2596627c5c (Linus Torvalds) Merge branch '\''upstream-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/mfasheh/ocfs2 (Common Ancestor)
	EOF

	test_cmp expect out
'

test_expect_success LIVE "($live/$at graph=$do_usegraph) Off format" '
	git $usegraph --no-pager show --merge-graph=off $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show --merge-graph=off $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show --merge-graph=off $at 5>out &&
	cat >expect <<-EOF &&
		commit 6e35c24b9f5b2f68732910d2138bc0eb1b477ab1
		Merge: d0f2948568 e47b207a5b
		Author: Linus Torvalds <torvalds@woody.linux-foundation.org>
		Date:   Wed Jan 24 07:42:31 2007 -0800

		    Merge branch '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    
		    * '\''upstream-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6:
		      mv643xx_eth: Fix race condition in mv643xx_eth_free_tx_descs
		      s2io bogus memset

	EOF

	test_cmp expect out
'
at=ff7eba15ae6
test_expect_success LIVE "($live/$at graph=$do_usegraph) purpose format" '
	f=purpose &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit ff7eba15ae65e4299fd9e0fbf067477ce6b43d91
		Merge: fed954dafc 3c92cae74b
		Author: Jeff Garzik <jgarzik@pobox.com>
		Date:   Tue Dec 13 00:01:02 2005 -0500

		    Merge branch '\''e1000'\''

		Merge graph:
		    *   v2.6.15-rc1-79-gff7eba15ae (Jeff Garzik) Merge branch '\''e1000'\'' (This Commit)
		    |\  
		    | * v2.6.15-rc1-215-g3c92cae74b (Jeff Garzik) Merge branch '\''master'\'' (Branch)
		    | * v2.6.15-rc1-214-gfd8a882b61 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-213-gc8a4f06e4b (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-212-g4ab4326779 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-211-g30765528d1 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-210-ge1d7a2de6c (Jeff Garzik) Merge branch '\''linville-e1000'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    * | v2.6.15-rc1-78-gfed954dafc (Stephen Hemminger) [PATCH] sky2: version 0.10 (Merge Head)
		    * | v2.6.15-rc1-6-g638cbac8de (Jeff Garzik) Merge branch '\''master'\''
		    |\| 
		    | * v2.6.15-rc1-209-gfc71fe40d2 (Martin Schwidefsky) [PATCH] s390: fix class_device_create calls in 3270 the driver (Merge Base)
		    * | v2.6.15-rc1-5-gf055408957 (Jeff Garzik) Merge branch '\''master'\''
		    |/  
		    * v2.6.15-rc1 (Linus Torvalds) Linux v2.6.15-rc1 (Common Ancestor, tag: v2.6.15-rc1)
	EOF

	test_cmp expect.$f out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) effect format" '
	f=effect &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit ff7eba15ae65e4299fd9e0fbf067477ce6b43d91
		Merge: fed954dafc 3c92cae74b
		Author: Jeff Garzik <jgarzik@pobox.com>
		Date:   Tue Dec 13 00:01:02 2005 -0500

		    Merge branch '\''e1000'\''

		Merge graph:
		    *   v2.6.15-rc1-79-gff7eba15ae (Jeff Garzik) Merge branch '\''e1000'\'' (This Commit)
		    |\  
		    | * v2.6.15-rc1-215-g3c92cae74b (Jeff Garzik) Merge branch '\''master'\'' (Branch)
		    | * v2.6.15-rc1-214-gfd8a882b61 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-213-gc8a4f06e4b (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-212-g4ab4326779 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-211-g30765528d1 (Jeff Garzik) Merge branch '\''master'\''
		    | * v2.6.15-rc1-210-ge1d7a2de6c (Jeff Garzik) Merge branch '\''linville-e1000'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    * | v2.6.15-rc1-78-gfed954dafc (Stephen Hemminger) [PATCH] sky2: version 0.10 (Merge Head)
		    * | v2.6.15-rc1-6-g638cbac8de (Jeff Garzik) Merge branch '\''master'\''
		    |\| 
		    | * v2.6.15-rc1-209-gfc71fe40d2 (Martin Schwidefsky) [PATCH] s390: fix class_device_create calls in 3270 the driver (Merge Base)
		    * | v2.6.15-rc1-5-gf055408957 (Jeff Garzik) Merge branch '\''master'\''
		    |/  
		    * v2.6.15-rc1 (Linus Torvalds) Linux v2.6.15-rc1 (Common Ancestor, tag: v2.6.15-rc1)
	EOF

	test_cmp expect.$f out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) summary format" '
	f=summary &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit ff7eba15ae65e4299fd9e0fbf067477ce6b43d91
		Merge: fed954dafc 3c92cae74b
		Author: Jeff Garzik <jgarzik@pobox.com>
		Date:   Tue Dec 13 00:01:02 2005 -0500

		    Merge branch '\''e1000'\''

		Merge graph:
		    *   v2.6.15-rc1-79-gff7eba15ae (Jeff Garzik) Merge branch '\''e1000'\'' (This Commit)
		    |\  
		    | *   v2.6.15-rc1-215-g3c92cae74b (Jeff Garzik) Merge branch '\''master'\'' (Branch)
		    | |\  
		    | * \   v2.6.15-rc1-214-gfd8a882b61 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \  
		    | * \ \   v2.6.15-rc1-213-gc8a4f06e4b (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \  
		    | * | | | v2.6.15-rc1-212-g4ab4326779 (Jeff Garzik) Merge branch '\''master'\''
		    | * | | |   v2.6.15-rc1-211-g30765528d1 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \ \  
		    | * \ \ \ \   v2.6.15-rc1-210-ge1d7a2de6c (Jeff Garzik) Merge branch '\''linville-e1000'\'' of git://git.tuxdriver.com/git/netdev-jwl (Adapted Backport #1 Merge)
		    | |\ \ \ \ \  
		    | | * | | | | 6b27adb607 (John W. Linville) [PATCH] e1000: zero-out pointers in e1000_free_desc_rings
		    | | * | | | | e98fc4aae1 (John W. Linville) [PATCH] e1000: avoid leak when e1000_setup_loopback_test fails
		    * | | | | | | v2.6.15-rc1-78-gfed954dafc (Stephen Hemminger) [PATCH] sky2: version 0.10 (Merge Head)
		    * | | | | | |   v2.6.15-rc1-58-gb1086eef81 (Jeff Garzik) Merge branch '\''master'\'' (Draft #2 Merge)
		    |\ \ \ \ \ \ \  
		    | * | | | | | | v2.6.15-rc1-459-g49d7bc6428 (Linus Torvalds) Revert revert of "[SCSI] fix usb storage oops"
		    | * | | | | | | v2.6.15-rc1-458-g5036805be7 (NeilBrown) [PATCH] md: use correct size of raid5 stripe cache when measuring how full it is
		    | * | | | | | | v2.6.15-rc1-457-g3795bb0fc5 (NeilBrown) [PATCH] md: fix a use-after-free bug in raid1
		    | * | | | | | | v2.6.15-rc1-456-g0de502aa44 (Andrew Morton) [PATCH] raw driver: Kconfig fix
		    | * | | | | | | v2.6.15-rc1-455-ga64882e795 (Dave Jones) [PATCH] ACPI: fix sleeping whilst atomic warnings on resume
		    | * | | | | | | v2.6.15-rc1-454-g66d43e98ea (Haren Myneni) [PATCH] fix in __alloc_bootmem_core() when there is no free page in first node'\''s memory
		    | * | | | | | | v2.6.15-rc1-453-gff9569bc55 (Yasunori Goto) [PATCH] Fix Kconfig of DMA32 for ia64
		    | * | | | | | | v2.6.15-rc1-452-g1393c3edc3 (Nicolas Pitre) [PATCH] input: fix ucb1x00-ts breakage after conversion to dynamic input_dev allocation
		    | * | | | | | | v2.6.15-rc1-451-g68799398ce (Dave Jones) [PATCH] broken cast in parport_pc
		    | * | | | | | | v2.6.15-rc1-450-gbf8d5c52c3 (Keshavamurthy Anil S) [PATCH] kprobes: increment kprobe missed count for multiprobes
		    | * | | | | | | v2.6.15-rc1-449-g00d7c05ab1 (Keshavamurthy Anil S) [PATCH] kprobes: no probes on critical path
		    | * | | | | | | v2.6.15-rc1-448-gcda315aba3 (Matt Domsch) [PATCH] ipmi: fix panic generator ID
		    | * | | | | | | v2.6.15-rc1-447-gdd81540810 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3151) I2C ID renamed to I2C_DRIVERID_INFRARED
		    | * | | | | | | v2.6.15-rc1-446-g3639c8619d (Sascha Sommer) [PATCH] V4L/DVB: (3113) Convert em28xx to use vm_insert_page instead of remap_pfn_range
		    | * | | | | | | v2.6.15-rc1-445-g225a0cb671 (Ricardo Cerqueira) [PATCH] V4L/DVB: (3135) Fix tuner init for Pinnacle PCTV Stereo
		    | * | | | | | | v2.6.15-rc1-444-g674434c691 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 4
		    | * | | | | | | v2.6.15-rc1-443-gafd1a0c9ac (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 3
		    | * | | | | | | v2.6.15-rc1-442-g808824b5f7 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086b) Whitespaces cleanups part 2
		    | * | | | | | | v2.6.15-rc1-441-g9101e6222c (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086a) Whitespaces cleanups part 1
		    | * | | | | | | v2.6.15-rc1-440-g68352e6ee3 (Hugh Dickins) [PATCH] mips: setup_zero_pages count 1
		    | * | | | | | | v2.6.15-rc1-439-g7a4ae749a4 (Pierre Ossman) [PATCH] Add try_to_freeze to kauditd
		    | * | | | | | | v2.6.15-rc1-438-gbf001b2679 (Pekka J Enberg) [PATCH] uml: fix compile error for tt
		    | * | | | | | | v2.6.15-rc1-437-g8140a5005b (John McCutchan) [PATCH] inotify: add two inotify_add_watch flags
		    | * | | | | | | v2.6.15-rc1-436-gb4788f6d55 (Jens Axboe) [PATCH] cciss: double put_disk()
		    | * | | | | | | v2.6.15-rc1-435-gadad0f331f (Keshavamurthy Anil S) [PATCH] kprobes: fix race in aggregate kprobe registration
		    | * | | | | | | v2.6.15-rc1-434-gb88cb42428 (Ingo Molnar) [PATCH] add hlist_replace_rcu()
		    | * | | | | | | v2.6.15-rc1-433-g5650b736ad (Matt Helsley) [PATCH] Add timestamp field to process events
		    | * | | | | | | v2.6.15-rc1-432-g64123fd42c (Matt Helsley) [PATCH] Add getnstimestamp function
		    | * | | | | | | v2.6.15-rc1-431-g894ec8707c (Daniel Drake) [PATCH] Fix listxattr() for generic security attributes
		    | * | | | | | | v2.6.15-rc1-430-gc3f5902325 (Srivatsa Vaddagiri) [PATCH] Fix RCU race in access of nohz_cpu_mask
		    | * | | | | | | v2.6.15-rc1-429-g89d46b8778 (Srivatsa Vaddagiri) [PATCH] Fix bug in RCU torture test
		    | * | | | | | | v2.6.15-rc1-428-gab4720ec76 (Dipankar Sarma) [PATCH] add rcu_barrier() synchronization point
		    | * | | | | | | v2.6.15-rc1-427-g85b8724249 (Andreas Gruenbacher) [PATCH] ext3: fix mount options documentation
		    | * | | | | | | v2.6.15-rc1-426-g6b6a462c4a (Andreas Schwab) [PATCH] KERNELRELEASE depends on CONFIG_LOCALVERSION
		    | * | | | | | | v2.6.15-rc1-425-g82584ef75b (Shaohua Li) [PATCH] x86: fix NMI with CPU hotplug
		    | * | | | | | | v2.6.15-rc1-424-gb3e55c727f (Mao, Bibo) [PATCH] Kprobes: Reference count the modules when probed on it
		    | * | | | | | | v2.6.15-rc1-423-g3fe968f167 (Andrew Morton) [PATCH] blkmtd: use clear_page_dirty()
		    | * | | | | | | v2.6.15-rc1-422-g67121172f9 (Linus Torvalds) Allow arbitrary read-only shared pfn-remapping too
		    | * | | | | | | v2.6.15-rc1-421-g913f2d792f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | | | v2.6.15-rc1-420-gfe3f2053fd (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | | | | v2.6.15-rc1-419-g7fc7e2eeec (Linus Torvalds) Remove (at least temporarily) the "incomplete PFN mapping" support
		    | * | | | | | | v2.6.15-rc1-418-gfb155c1619 (Linus Torvalds) Allow arbitrary shared PFNMAP'\''s
		    | * | | | | | | v2.6.15-rc1-417-ge4f5c82a92 (Mauro Carvalho Chehab) [PATCH] V4L/DVB (3087) fix analog NTSC for pcHDTV 3000
		    | | |_|_|_|_|/  
		    | |/| | | | |   
		    * | | | | | | v2.6.15-rc1-57-g003a20c81e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | | 
		    | * | | | | | v2.6.15-rc1-416-g436b0f76f2 (Linus Torvalds) Linux v2.6.15-rc5 (tag: v2.6.15-rc5)
		    | * | | | | | v2.6.15-rc1-415-g6015d2c4ca (Linus Torvalds) Link USB drivers later in the kernel
		    | * | | | | | v2.6.15-rc1-414-ge3c3374fbf (Linus Torvalds) Make vm_insert_page() available to NVidia module
		    | * | | | | | v2.6.15-rc1-413-g0ceaacc978 (Nick Piggin) [PATCH] Fix up per-cpu page batch sizes
		    | * | | | | | v2.6.15-rc1-412-g9a40525788 (Tejun Heo) [PATCH] libata: fix ata_scsi_pass_thru error handling
		    | | |_|_|_|/  
		    | |/| | | |   
		    * | | | | | v2.6.15-rc1-56-g2fde9901f6 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | 
		    | * | | | | v2.6.15-rc1-411-g3b6efee923 (Trond Myklebust) NFSv4: Fix an Oops in the synchronous write path
		    | * | | | | v2.6.15-rc1-410-g5ba7cc4801 (Trond Myklebust) NFS: Fix post-op attribute revalidation...
		    | * | | | | v2.6.15-rc1-409-gbb713d6d38 (Trond Myklebust) NFS: use set_page_writeback() in the appropriate places
		    | * | | | | v2.6.15-rc1-408-gbb184f3356 (Trond Myklebust) SUNRPC: Fix Oopsable condition in rpc_pipefs
		    | * | | | | v2.6.15-rc1-407-g24aa1fe677 (Trond Myklebust) NFS: Fix a few further cache consistency regressions
		    | * | | | | v2.6.15-rc1-406-g223db122bf (Steve Dickson) NFS: Fix cache consistency regression
		    | * | | | | v2.6.15-rc1-405-gb3c6aeb3ce (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-404-gaf2eb17bac (Linus Torvalds) Add missing "local_irq_enable()" to C2/C3 exit logic
		    | * | | | | v2.6.15-rc1-403-g1b0997f561 (Linus Torvalds) Revert "[SCSI] fix usb storage oops"
		    | * | | | | v2.6.15-rc1-402-g2741049e66 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/jejb/scsi-rc-fixes-2.6
		    | * | | | | v2.6.15-rc1-401-g2a298a35eb (Nick Piggin) [PATCH] Fix TIF_POLLING_NRFLAG in ACPI idle routines
		    | * | | | | v2.6.15-rc1-400-gdeda498710 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-399-gca98f825ea (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | | v2.6.15-rc1-398-gb67c26e4fc (Linus Torvalds) Merge branch '\''upstream'\'' of git://ftp.linux-mips.org/pub/scm/upstream-linus
		    | * | | | | v2.6.15-rc1-397-gc6b79418a4 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | | | v2.6.15-rc1-396-gf327220b14 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | * | | | | v2.6.15-rc1-395-g31b3c31bca (Michael Krufky) [PATCH] V4l/dvb: Fix typo, removing incorrect info from CONFIG_BT848_DVB kconfig entry.
		    | * | | | | v2.6.15-rc1-394-ga72403594a (Mike Isely) [PATCH] V4l/dvb: Restore missing tuner definition for Hauppauge tuner type 0x103
		    | * | | | | v2.6.15-rc1-393-gab60e303cd (Hans Verkuil) [PATCH] V4L/dvb: fix kernel message (print of %s from random pointer)
		    | * | | | | v2.6.15-rc1-392-g3535396d3a (Mauro Carvalho Chehab) [PATCH] V4L/DVB: SCM update
		    | * | | | | v2.6.15-rc1-391-gf05cb3239d (Carlos Silva) [PATCH] DVB: BUDGET CI card depends on STV0297 demodulator.
		    | * | | | | v2.6.15-rc1-390-g48063a75af (Denis Vlasenko) [PATCH] DVB: Fixes ifs in ves1820 set symbolrate().
		    | * | | | | v2.6.15-rc1-389-g1130ca45c7 (Ralph Metzler) [PATCH] DVB: Fix locking to prevent Oops on SMP systems
		    | * | | | | v2.6.15-rc1-388-g9b9225f0f0 (Steven Toth) [PATCH] DVB: Update Steve'\''s email address.
		    | * | | | | v2.6.15-rc1-387-g15ac8e663b (Adrian Bunk) [PATCH] DVB: Small cleanups and CodeStyle fixes
		    | * | | | | v2.6.15-rc1-386-g18e55eea01 (Tim Schmielau) [PATCH] DVB: Include fixes for 2.6.15-rc1 for removing sched.h from module.h
		    | * | | | | v2.6.15-rc1-385-g363bbf42da (Patrick Boettcher) [PATCH] DVB: Fixed incorrect usage at the private state of the dvb-usb-devices
		    | * | | | | v2.6.15-rc1-384-gded9284684 (Andrew de Quincey) [PATCH] DVB: Fix locking problems and code cleanup
		    | * | | | | v2.6.15-rc1-383-g69459f3d2f (Oliver Endriss) [PATCH] DVB: Fixed DiSEqC timing for saa7146-based budget cards
		    | * | | | | v2.6.15-rc1-382-gf95006f895 (Hans Verkuil) [PATCH] V4L: Add workaround for Hauppauge PVR150 with certain NTSC tuner models
		    | * | | | | v2.6.15-rc1-381-g0fe22865dd (Steven Toth) [PATCH] V4L: Fixed eeprom handling for cx88 and added Nova-T PCI model 90003
		    | * | | | | v2.6.15-rc1-380-gbbf7871e1c (Michael H. Schimek) [PATCH] V4L: Fix bttv ioctls VIDIOC_ENUMINPUT, VIDIOCGTUNER, VIDIOC_QUERYCAP
		    | * | | | | v2.6.15-rc1-379-gfd1eab73d5 (Reimar Doeffinger) [PATCH] V4L: Fix crash when not compiled as module
		    | * | | | | v2.6.15-rc1-378-g1bcd2a3671 (Dwaine Garden) [PATCH] V4L: Write cached value to correct register for SECAM
		    | * | | | | v2.6.15-rc1-377-g13c72805b3 (Michael H. Schimek) [PATCH] V4L: Fixes Bttv raw format to fix VIDIOCSPICT ioctl
		    | * | | | | v2.6.15-rc1-376-g943a49027b (Adrian Bunk) [PATCH] V4L: Makes needlessly global code static
		    | * | | | | v2.6.15-rc1-375-g769e24382d (Mauro Carvalho Chehab) [PATCH] V4L: Some funcions now static and I2C hw code for IR
		    | * | | | | v2.6.15-rc1-374-g6f502b8a78 (Mauro Carvalho Chehab) [PATCH] V4L: Enables audio DMA setting on cx88 chips, even when dma not in use
		    | * | | | | v2.6.15-rc1-373-gc87c948ebd (Michael H. Schimek) [PATCH] V4L: Bttv bytes per line fix
		    | * | | | | v2.6.15-rc1-372-g50ab5edc97 (Nickolay V. Shmyrev) [PATCH] V4L: Fix read() bugs in bttv driver
		    | * | | | | v2.6.15-rc1-371-g3b86b9999d (Mauro Carvalho Chehab) [PATCH] V4L: Removed audio DMA enabling from cx88-core
		    | * | | | | v2.6.15-rc1-370-g53a7338af6 (Ian Pickworth) [PATCH] V4L: Fixes nicam sound
		    | * | | | | v2.6.15-rc1-369-g3ca0ea9806 (Steven Toth) [PATCH] V4L: tveeprom MAC address parsing/cleanup
		    | * | | | | v2.6.15-rc1-368-g759324c3c4 (Steven Toth) [PATCH] V4: Include comments for DVB models and includes missing ones
		    | * | | | | v2.6.15-rc1-367-g97cb445df6 (Luiz Capitulino) [PATCH] V4L: Fixes warning at bttv-driver.c
		    | * | | | | v2.6.15-rc1-366-gf5b974cb16 (Ricardo Cerqueira) [PATCH] V4L: Fix hotplugging issues with saa7134
		    | * | | | | v2.6.15-rc1-365-g938606b02b (Sigmund Augdal Helberg) [PATCH] V4L: Fixes maximum number of VBI devices
		    | * | | | | v2.6.15-rc1-364-gdb1d1d57e9 (David Howells) [PATCH] Keys: Fix permissions check for update vs add
		    | * | | | | v2.6.15-rc1-363-g5c72c34371 (Eugene Surovegin) [PATCH] ppc32: fix treeboot image entrypoint
		    | * | | | | v2.6.15-rc1-362-g42ea0d0378 (Vitaly Bordug) [PATCH] ppc32: Fix incorrect PCI frequency value
		    | * | | | | v2.6.15-rc1-361-g00c1bd54d8 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6
		    | | |_|_|/  
		    | |/| | |   
		    * | | | | v2.6.15-rc1-17-ge538af42e4 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | 
		    | * | | | v2.6.15-rc1-360-g5666c0947e (Linus Torvalds) Linux v2.6.15-rc4 (tag: v2.6.15-rc4)
		    | * | | | v2.6.15-rc1-359-gd2149b5423 (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-358-g25741b3e43 (Steve French) [CIFS] For previous fix, mode on mkdir needed S_IFDIR left out.
		    | * | | | v2.6.15-rc1-357-g2a138ebb01 (Steve French) [CIFS] Missing parenthesis and typo in previous fix
		    | * | | | v2.6.15-rc1-356-g606c0dafbe (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-355-g6ab16d2495 (Steve French) [CIFS] Fix umount --force to wake up the pending response queue, not just the request queue. Also periodically wakeup response_q so threads can check if stuck requests have timed out. Workaround Windows server illegal smb length on transact2 findfirst response.
		    | * | | | v2.6.15-rc1-354-g6473a559c3 (Steve French) [CIFS] Fix missing permission check on setattr when noperm mount option is disabled.  Also set mode, uid, gid better on mkdir and create for the case when Unix Extensions is not enabled and setuids is enabled. This is necessary to fix the hole in which chown could be allowed for non-root users in some cases if root mounted, and also to display the mode and uid properly in some cases.
		    | * | | | v2.6.15-rc1-353-g3abb92722a (Steve French) [CIFS] When file is deleted locally but later recreated on the server fix cifs negative dentries so they are freed faster (not requiring umount or readdir e.g.) so the client recognizes the new file on the server more quickly.
		    | * | | | v2.6.15-rc1-352-g458af5439f (Adrian Bunk) [PATCH] drivers/scsi/dpt_i2o.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-351-g2012a116d9 (Adrian Bunk) [PATCH] drivers/infiniband/core/mad.c: fix use-after-release case
		    | * | | | v2.6.15-rc1-350-g16a6317331 (Adrian Bunk) [PATCH] drivers/message/i2o/pci.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-349-g42aacfba6c (Linus Torvalds) Merge branch '\''drm-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-348-gb3eb67a2ab (Trond Myklebust) SUNRPC: Funny looking code in __rpc_purge_upcall
		    | * | | | v2.6.15-rc1-347-gb37b03b705 (Trond Myklebust) NFS: Fix a spinlock recursion inside nfs_update_inode()
		    | * | | | v2.6.15-rc1-346-gff6040667a (Trond Myklebust) NFSv4: Fix typo in lock caching
		    | * | | | v2.6.15-rc1-345-g36f20c6df7 (Trond Myklebust) NFSv4: Fix buggy nfs_wait_on_sequence()
		    | * | | | v2.6.15-rc1-344-gaf95598744 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | v2.6.15-rc1-343-g4ad5bd2568 (Linus Torvalds) Merge git://oss.sgi.com:8090/oss/git/xfs-2.6
		    | * | | | v2.6.15-rc1-342-gcd0cca7bf5 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-341-g6d9885a8ce (Jasper Spaans) [PATCH] fbcon: fix obvious bug in fbcon logo rotation code
		    | * | | | v2.6.15-rc1-340-g33bc227e4e (Linus Torvalds) Merge branch '\''drm-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-339-g569cfaadb0 (Nicolas Kaiser) [PATCH] usb serial: remove redundant include
		    | * | | | v2.6.15-rc1-338-g8dd396ec7b (Randy Dunlap) [PATCH] USB: kernel-doc for linux/usb.h
		    | * | | | v2.6.15-rc1-337-g63dc3ff3e0 (David Härdeman) [PATCH] USB: fix USB key generates ioctl_internal_command errors issue
		    | * | | | v2.6.15-rc1-336-g21b1861fb2 (David Brownell) [PATCH] USB: ohci, move ppc asic tweaks nearer pci
		    | * | | | v2.6.15-rc1-335-g188075211c (David Brownell) [PATCH] USB: EHCI updates split init/reinit logic for resume
		    | * | | | v2.6.15-rc1-334-gabcc944806 (David Brownell) [PATCH] USB: EHCI updates mostly whitespace cleanups
		    | * | | | v2.6.15-rc1-333-gf03c17fc9a (David Brownell) [PATCH] USB: EHCI updates
		    | * | | | v2.6.15-rc1-332-gb4723ae3cc (Ian Abbott) [PATCH] USB: ftdi_sio: new IDs for KOBIL devices
		    | * | | | v2.6.15-rc1-331-g0b67ba6360 (Damian Wrobel) [PATCH] USB: SN9C10x driver - bad page state fix
		    | * | | | v2.6.15-rc1-330-gcac1a29346 (Daniel Marjamäki) [PATCH] PCI: direct.c: DBG
		    | * | | | v2.6.15-rc1-329-gf366633fc3 (Randy Dunlap) [PATCH] PCI: kernel-doc fix for pci-acpi.c
		    | * | | | v2.6.15-rc1-328-ged6d14f976 (Rajesh Shah) [PATCH] PCI: remove bogus resource collision error
		    | * | | | v2.6.15-rc1-327-g5a49f2036a (Rajesh Shah) [PATCH] PCI Express Hotplug: clear sticky power-fault bit
		    | * | | | v2.6.15-rc1-326-gdcb890749b (Daniel Marjamäkia) [PATCH] PCI: trivial printk updates in common.c
		    | * | | | v2.6.15-rc1-325-g657a19ebb7 (Eugeniy Meshcheryakov) [PATCH] hwmon: hdaps missing an axis
		    | * | | | v2.6.15-rc1-324-g07eab46db7 (Jean Delvare) [PATCH] hwmon: Fix missing it87 fan div init
		    | * | | | v2.6.15-rc1-323-gd0d3cd6965 (Jean Delvare) [PATCH] hwmon: Fix lm78 VID conversion
		    | * | | | v2.6.15-rc1-322-g2723ab91cb (Yuan Mu) [PATCH] hwmon: Fix missing boundary check when setting W83627THF in0 limits
		    | * | | | v2.6.15-rc1-321-g1adc123079 (Josh Boyer) [PATCH] Add more SCM trees to MAINTAINERS
		    | * | | | v2.6.15-rc1-320-g50306fb539 (Jody McIntyre) [PATCH] Clarify T: field in MAINTAINERS
		    | * | | | v2.6.15-rc1-319-g2c560ace15 (Josh Boyer) [PATCH] MTD git tree location added to MAINTAINERS
		    | * | | | v2.6.15-rc1-318-g2b08c8d046 (Alan Stern) [PATCH] Small fixes to driver core
		    | * | | | v2.6.15-rc1-317-g133747e8d1 (Olaf Rempel) [BRIDGE]: recompute features when adding a new device
		    | * | | | v2.6.15-rc1-316-gde919820cf (Benoit Boissinot) [NETFILTER]: ip_conntrack_netlink.c needs linux/interrupt.h
		    | * | | | v2.6.15-rc1-315-g479ef592f3 (Oleg Drokin) [PATCH] 32bit integer overflow in invalidate_inode_pages2()
		    | * | | | v2.6.15-rc1-314-g02b7068221 (Andrew Morton) [PATCH] jffs2 debug gcc-2.9x fix
		    | * | | | v2.6.15-rc1-313-g5e391dc9e3 (David Gibson) [PATCH] powerpc: fix for hugepage areas straddling 4GB boundary
		    | * | | | v2.6.15-rc1-312-ge9b15b54d3 (Benjamin Herrenschmidt) [PATCH] Fix crash in unregister_console()
		    | * | | | v2.6.15-rc1-311-g962b564cf1 (Oleg Nesterov) [PATCH] fix do_wait() vs exec() race
		    | * | | | v2.6.15-rc1-310-g8bf1101bd5 (Jim Keniston) [PATCH] kprobes: Fix return probes on sys_execve
		    | * | | | v2.6.15-rc1-309-g7c72aaf296 (Hugh Dickins) [PATCH] mm: fill arch atomic64 gaps
		    | * | | | v2.6.15-rc1-308-g7ce774b480 (Hugh Dickins) [PATCH] mm: powerpc init_mm without ptlock
		    | * | | | v2.6.15-rc1-307-g01edcd891c (Hugh Dickins) [PATCH] mm: powerpc ptlock comments
		    | * | | | v2.6.15-rc1-306-gcc3327e7df (Hugh Dickins) [PATCH] mm: unbloat get_futex_key
		    | * | | | v2.6.15-rc1-305-g7b6ac9dffe (Hugh Dickins) [PATCH] mm: update split ptlock Kconfig
		    | * | | | v2.6.15-rc1-304-gc101e77301 (Andrew Morton) [PATCH] revert floppy-fix-read-only-handling
		    | * | | | v2.6.15-rc1-303-gc2b5a251b9 (Matthew Wilcox) [PATCH] Check the irq number is within bounds
		    | * | | | v2.6.15-rc1-302-g2d0ebb3603 (Linus Torvalds) Revert "[NET]: Shut up warnings in net/core/flow.c"
		    | * | | | v2.6.15-rc1-301-g1778d55edb (Linus Torvalds) compat-ioctl.c: fix compile with no CONFIG_JBD
		    | * | | | v2.6.15-rc1-300-gac3461ad63 (Linus Torvalds) Fix up GFP_ZONEMASK for GFP_DMA32 usage
		    | * | | | v2.6.15-rc1-299-g4b4a27dff4 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * | | | v2.6.15-rc1-298-ge6d184e331 (Neil Horman) [NET]: Fix ifenslave to not fail on lack of IP information
		    | * | | | v2.6.15-rc1-297-g00cb277a4a (Pablo Neira Ayuso) [NETFILTER] ctnetlink: Fix refcount leak ip_conntrack/nat_proto
		    | * | | | v2.6.15-rc1-296-g0ff60a4567 (Jamal Hadi Salim) [IPV4]: Fix secondary IP addresses after promotion
		    | * | | | v2.6.15-rc1-295-gc27bd492fd (Herbert Xu) [NETLINK]: Use tgid instead of pid for nlmsg_pid
		    | * | | | v2.6.15-rc1-294-gaf2b4079ab (Russell King) [NET]: Shut up warnings in net/core/flow.c
		    | * | | | v2.6.15-rc1-293-gb3a5225f31 (Roman Zippel) [PATCH] prefer pkg-config for the QT check
		    | * | | | v2.6.15-rc1-292-g7692c5dd48 (Jonathan E Brassow) [PATCH] device-mapper raid1: drop mark_region spinlock fix
		    | * | | | v2.6.15-rc1-291-g233886dd32 (jblunck@suse.de) [PATCH] device-mapper snapshot: bio_list fix
		    | * | | | v2.6.15-rc1-290-g640eb3b045 (Stefan Bader) [PATCH] device-mapper dm-mpath: endio spinlock fix
		    | * | | | v2.6.15-rc1-289-g0e56822d30 (Alasdair G Kergon) [PATCH] device-mapper: mirror log bitset fix
		    | * | | | v2.6.15-rc1-288-gc4cc66351a (Alasdair G Kergon) [PATCH] device-mapper: list_versions fix
		    | * | | | v2.6.15-rc1-287-gb6fcc80d03 (Kiyoshi Ueda) [PATCH] device-mapper dm-ioctl: missing put in table load error case
		    | * | | | v2.6.15-rc1-286-g98766fbe60 (Randy Dunlap) [PATCH] kernel Doc/ URL corrections
		    | * | | | v2.6.15-rc1-285-g6c52f1377d (Dave Jones) [PATCH] dell_rbu driver depends on x86[64]
		    | * | | | v2.6.15-rc1-284-g79e448bf2d (Matthew Dobson) [PATCH] Fix a bug in scsi_get_command
		    | * | | | v2.6.15-rc1-283-ge738cf6d03 (Grant Coady) [PATCH] cpufreq: silence cpufreq for UP
		    | * | | | v2.6.15-rc1-282-g0bd0f9fb19 (Eric Paris) [PATCH] hugetlb: fix race in set_max_huge_pages for multiple updaters of nr_huge_pages
		    | * | | | v2.6.15-rc1-281-g5ef897c71a (Antonino A. Daplas) [PATCH] vgacon: Fix usage of stale height value on vc initialization
		    | * | | | v2.6.15-rc1-280-gb4627dea03 (Antonino A. Daplas) [PATCH] fbcon: Console Rotation - Fix wrong shift calculation
		    | * | | | v2.6.15-rc1-279-g74a8a65c52 (David Gibson) [PATCH] Fix hugetlbfs_statfs() reporting of block limits
		    | * | | | v2.6.15-rc1-278-g86e07ce71a (David Gibson) [PATCH] Fix error handling with put_compat_statfs()
		    | * | | | v2.6.15-rc1-277-gf3d48f0373 (Hugh Dickins) [PATCH] unpaged: fix sound Bad page states
		    | * | | | v2.6.15-rc1-276-g0b0db14c53 (Hugh Dickins) [PATCH] unpaged: copy_page_range vma
		    | * | | | v2.6.15-rc1-275-g689bcebfda (Hugh Dickins) [PATCH] unpaged: PG_reserved bad_page
		    | * | | | v2.6.15-rc1-274-gf57e88a8d8 (Hugh Dickins) [PATCH] unpaged: ZERO_PAGE in VM_UNPAGED
		    | * | | | v2.6.15-rc1-273-gee498ed730 (Hugh Dickins) [PATCH] unpaged: anon in VM_UNPAGED
		    | * | | | v2.6.15-rc1-272-g920fc356f5 (Hugh Dickins) [PATCH] unpaged: COW on VM_UNPAGED
		    | * | | | v2.6.15-rc1-271-g101d2be764 (Hugh Dickins) [PATCH] unpaged: VM_NONLINEAR VM_RESERVED
		    | * | | | v2.6.15-rc1-270-g0b14c179a4 (Hugh Dickins) [PATCH] unpaged: VM_UNPAGED
		    | * | | | v2.6.15-rc1-269-g664beed019 (Hugh Dickins) [PATCH] unpaged: unifdefed PageCompound
		    | * | | | v2.6.15-rc1-268-g1cdca61bf8 (Hugh Dickins) [PATCH] unpaged: sound nopage get_page
		    | * | | | v2.6.15-rc1-267-g83e9b7e929 (Hugh Dickins) [PATCH] unpaged: private write VM_RESERVED
		    | * | | | v2.6.15-rc1-266-ged5297a940 (Hugh Dickins) [PATCH] unpaged: get_user_pages VM_RESERVED
		    | * | | | v2.6.15-rc1-265-gaa1a64ee12 (Jeff Dike) [PATCH] uml: eliminate use of libc PAGE_SIZE
		    | * | | | v2.6.15-rc1-264-g17d469715c (Jeff Dike) [PATCH] uml: properly invoke x86_64 system calls
		    | * | | | v2.6.15-rc1-263-ge23181deec (Jeff Dike) [PATCH] uml: eliminate anonymous union and clean up symlink lossage
		    | * | | | v2.6.15-rc1-262-g39d730ab87 (Jeff Dike) [PATCH] uml: eliminate use of local in clone stub
		    | * | | | v2.6.15-rc1-261-g18317ab0ca (Richard Knutsson) [PATCH] net: Fix compiler-error on dgrs.c when !CONFIG_PCI
		    | * | | | v2.6.15-rc1-260-g989e4d6cbc (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/scjody/ieee1394
		    | * | | | v2.6.15-rc1-259-g5ea8051a23 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | | v2.6.15-rc1-258-g66b5920f61 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-257-g49bd96c2ca (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | * | | | v2.6.15-rc1-256-g8ad9ebb391 (Jens Axboe) [PATCH] as-iosched: remove state assertion in as_add_request()
		    | * | | | v2.6.15-rc1-255-gf9e6bfa141 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davej/agpgart
		    | * | | | v2.6.15-rc1-254-g1a324727ca (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | v2.6.15-rc1-253-gdb93a82fa9 (Dmitry Torokhov) [PATCH] Fix an OOPS is CinergyT2
		    | * | | | v2.6.15-rc1-252-g9e18fcdd34 (Andi Kleen) [PATCH] Remove compat ioctl semaphore
		    | * | | | v2.6.15-rc1-251-ge6c667592e (Jacob.Shin@amd.com) [PATCH] Fix x86_64/msr.h interface to agree with i386/msr.h
		    | * | | | v2.6.15-rc1-250-gfbe83e209a (Ashok Raj) [PATCH] Register disabled CPUs
		    | * | | | v2.6.15-rc1-249-gd7169160bb (Andi Kleen) [PATCH] i386: Use bigsmp for > 8 core Opteron systems
		    | * | | | v2.6.15-rc1-248-g252ec9e28f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/sfrench/cifs-2.6
		    | * | | | v2.6.15-rc1-247-gd4892279d7 (Dmitry Torokhov) Fix missing initialization in ir-kbd-gpio.c
		    | * | | | v2.6.15-rc1-246-gd271d1c221 (Dmitry Torokhov) Fix an OOPS when initializing IR remote on saa7134
		    | * | | | v2.6.15-rc1-245-g9e50afd0cb (Dmitry Torokhov) Input: make serio and gameport more swsusp friendly
		    | * | | | v2.6.15-rc1-244-gbd0ef2356c (Dmitry Torokhov) Input: handle failures in input_register_device()
		    | * | | | v2.6.15-rc1-243-ge597f0c80d (Dmitry Torokhov) Input: uinput - don'\''t use "interruptible" in FF code
		    | * | | | v2.6.15-rc1-242-g59c7c0377e (Dmitry Torokhov) Input: uinput - add UI_SET_SWBIT ioctl
		    | * | | | v2.6.15-rc1-241-g29506415a0 (Dmitry Torokhov) Input: uinput - convert to dynalloc allocation
		    | * | | | v2.6.15-rc1-240-ge753b650e1 (Miloslav Trmac) Input: wistron - disable wifi/bluetooth on suspend
		    | * | | | v2.6.15-rc1-239-ga5b0cc80bc (Dmitry Torokhov) Input: wistron - add PM support
		    | * | | | v2.6.15-rc1-238-g22a397e2c1 (Dmitry Torokhov) Input: wistron - convert to dynamic input_dev allocation
		    | * | | | v2.6.15-rc1-237-g84b256a663 (Bernhard Rosenkraenzer) Input: wistron - add support for Acer Aspire 1500 notebooks
		    | * | | | v2.6.15-rc1-236-ge9fb028ea2 (Andrew Morton) Input: wistron - disable for x86_64
		    | * | | | v2.6.15-rc1-235-g5fc1468029 (Dmitry Torokhov) Input: add Wistron driver
		    | * | | | v2.6.15-rc1-234-g0d4c859734 (Dmitry Torokhov) Input: atkbd - speed up setting leds/repeat state
		    | | |_|/  
		    | |/| |   
		    * | | | v2.6.15-rc1-14-g4af452bd03 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-233-g3bedff1d73 (Linus Torvalds) Linux v2.6.15-rc2 (tag: v2.6.15-rc2)
		    | * | | v2.6.15-rc1-232-g44779149e9 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-231-g8ee3f40267 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | v2.6.15-rc1-230-g3b762d321a (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-drvmodel
		    | * | | v2.6.15-rc1-229-g29ac878a71 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | v2.6.15-rc1-228-g54c4e6b5fe (Paul Mackerras) powerpc: Fix bug in timebase synchronization on 32-bit SMP powermac
		    | * | | v2.6.15-rc1-227-g0212ddd839 (Paul Mackerras) powerpc: Merge spinlock.h
		    | * | | v2.6.15-rc1-226-g21a6290220 (Paul Mackerras) powerpc: move include/asm-ppc64/ptrace-common.h to arch/powerpc/kernel
		    | * | | v2.6.15-rc1-225-gf8ef270596 (Paul Mackerras) powerpc: Merge pci.h
		    | * | | v2.6.15-rc1-224-g047ea78465 (Paul Mackerras) powerpc: Trivially merge several headers from asm-ppc64 to asm-powerpc
		    | * | | v2.6.15-rc1-223-g800fc3eeb0 (David Gibson) [PATCH] powerpc: Remove imalloc.h
		    | * | | v2.6.15-rc1-222-g0e6850f615 (Paul Mackerras) Merge branch '\''mymerge'\'' of ssh://ozlabs.org/home/sfr/kernel-sfr
		    | * | | v2.6.15-rc1-221-ge53566409c (Benjamin Herrenschmidt) [PATCH] powerpc: Fix setting MPIC priority
		    * | | | v2.6.15-rc1-13-g625876f32e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-220-gb286e39207 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-219-gbcb6ad1f5a (David S. Miller) [COMPAT]: EXT3_IOC_SETVERSION is _IOW() not _IOR().
		    | * | | v2.6.15-rc1-218-g9b152d53b7 (Linus Torvalds) Merge branch '\''for-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | v2.6.15-rc1-217-g62ae144f56 (Linus Torvalds) Merge branch '\''parisc'\'' of master.kernel.org:/pub/scm/linux/kernel/git/kyle/parisc-2.6
		    | * | | v2.6.15-rc1-216-gbcd039b230 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://brick.kernel.dk/data/git/linux-2.6-block
		    | * | |   v2.6.15-rc1-215-ge67b23c71c (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | |\ \ \  
		    | * | | | v2.6.15-rc1-214-gd4bf205305 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * | | | v2.6.15-rc1-213-g8907e94be2 (Greg Kroah-Hartman) [PATCH] update Documentation/00-INDEX
		    | * | | | v2.6.15-rc1-212-gd36cc9d081 (Greg Kroah-Hartman) [PATCH] Add HOWTO do kernel development document to the Documentation directory
		    | * | | | v2.6.15-rc1-211-g6fb0425b99 (Jody McIntyre) [PATCH] Add SCM info to MAINTAINERS
		    | * | | | v2.6.15-rc1-210-gcdf2c465f0 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | | |/ /  
		    | |/| |   
		    * | | |   v2.6.15-rc1-12-gc902f981b7 (Jeff Garzik) Merge branch '\''upstream-fixes'\'' (Draft #1 Merge)
		    |\ \ \ \  
		    | | |/ /  
		    | |/| |   
		    | * | | v2.6.15-rc1-223-gf7492f17f2 (Jeff Garzik) [wireless hermes] build fix
		    | * | | v2.6.15-rc1-222-g51c83a946d (Jeff Garzik) Merge branch '\''upstream-fixes'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    * | | | v2.6.15-rc1-11-g97bae8dc96 (Jeff Garzik) Merge branch '\''upstream-fixes'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-221-gcea00da397 (Andrew Morton) [PATCH] git-netdev-all-ieee80211_get_payload-warning-fix
		    | * | | v2.6.15-rc1-220-gc5b42f343d (Gabriel A. Devenyi) [PATCH] drivers/net/wireless/hermes.c unsigned int comparision
		    | * | | v2.6.15-rc1-219-gcbf7c42b72 (Roger While) [PATCH] prism54 : Remove extraneous udelay/register read
		    | * | | v2.6.15-rc1-218-g3445470932 (Ralf Baechle) [PATCH] SAA9730: Add missing header bits.
		    | * | | v2.6.15-rc1-217-g0c0abbc580 (Ralf Baechle) [PATCH] au1000_eth: Include <linux/config.h>
		    | * | | v2.6.15-rc1-216-g70f1e002cf (Ralf Baechle) [PATCH] IOC3: Replace obsolete PCI API
		    | * | | v2.6.15-rc1-215-g620d9aa95b (John W. Linville) [PATCH] i82593.h: make header comment GPL-compatible
		    | * | | v2.6.15-rc1-214-g2afecc047e (Jesse Brandeburg) [PATCH] e100: re-enable microcode with more useful defaults
		    | * | | v2.6.15-rc1-213-gf1b8c63ef4 (Jeff Garzik) Merge branch '\''halasa-hdlc'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    | * | | v2.6.15-rc1-212-g9724212646 (Jeff Garzik) Merge branch '\''for-jeff'\'' of git://electric-eye.fr.zoreil.com/home/romieu/linux-2.6
		    | * | | v2.6.15-rc1-211-ge52542443a (Russell King) [PATCH] smc91x: fix bank mismatch
		    | * | | v2.6.15-rc1-210-g5d0571d915 (Nicolas Pitre) [PATCH] smc91x: fix one source of spurious interrupts
		    | |/ /  
		    * | | v2.6.15-rc1-6-g638cbac8de (Jeff Garzik) Merge branch '\''master'\'' (Incremental Merge #2)
		    |\| | 
		    | * | v2.6.15-rc1-209-gfc71fe40d2 (Martin Schwidefsky) [PATCH] s390: fix class_device_create calls in 3270 the driver (Merge Base, Alt Merge Base #2, Draft #2 Origin, Draft #1 Origin)
		    * | | v2.6.15-rc1-5-gf055408957 (Jeff Garzik) Merge branch '\''master'\'' (Initial Merge)
		    |\| | 
		    | |/  
		    |/|   
		    | * v2.6.15-rc1-138-g4060994c3e (Linus Torvalds) Merge x86-64 update from Andi (Alt Merge Base #1)
		    |/  
		    * v2.6.15-rc1 (Linus Torvalds) Linux v2.6.15-rc1 (Common Ancestor, Adapted Backport #1 Origin, tag: v2.6.15-rc1)
	EOF

	test_cmp expect.$f out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) diagnosis format" '
	f=diagnosis &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit ff7eba15ae65e4299fd9e0fbf067477ce6b43d91
		Merge: fed954dafc 3c92cae74b
		Author: Jeff Garzik <jgarzik@pobox.com>
		Date:   Tue Dec 13 00:01:02 2005 -0500

		    Merge branch '\''e1000'\''

		Merge graph:
		    *   v2.6.15-rc1-79-gff7eba15ae (Jeff Garzik) Merge branch '\''e1000'\'' (This Commit)
		    |\  
		    | *   v2.6.15-rc1-215-g3c92cae74b (Jeff Garzik) Merge branch '\''master'\'' (Branch)
		    | |\  
		    | * \   v2.6.15-rc1-214-gfd8a882b61 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \  
		    | * \ \   v2.6.15-rc1-213-gc8a4f06e4b (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \  
		    | * \ \ \   v2.6.15-rc1-211-g30765528d1 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \ \  
		    | * \ \ \ \   v2.6.15-rc1-210-ge1d7a2de6c (Jeff Garzik) Merge branch '\''linville-e1000'\'' of git://git.tuxdriver.com/git/netdev-jwl (Adapted Backport #1 Merge)
		    | |\ \ \ \ \  
		    | | * | | | | 6b27adb607 (John W. Linville) [PATCH] e1000: zero-out pointers in e1000_free_desc_rings
		    | | * | | | | e98fc4aae1 (John W. Linville) [PATCH] e1000: avoid leak when e1000_setup_loopback_test fails
		    * | | | | | | v2.6.15-rc1-78-gfed954dafc (Stephen Hemminger) [PATCH] sky2: version 0.10 (Merge Head)
		    * | | | | | |   v2.6.15-rc1-58-gb1086eef81 (Jeff Garzik) Merge branch '\''master'\'' (Draft #2 Merge)
		    |\ \ \ \ \ \ \  
		    | * | | | | | | v2.6.15-rc1-459-g49d7bc6428 (Linus Torvalds) Revert revert of "[SCSI] fix usb storage oops"
		    | * | | | | | | v2.6.15-rc1-458-g5036805be7 (NeilBrown) [PATCH] md: use correct size of raid5 stripe cache when measuring how full it is
		    | * | | | | | | v2.6.15-rc1-457-g3795bb0fc5 (NeilBrown) [PATCH] md: fix a use-after-free bug in raid1
		    | * | | | | | | v2.6.15-rc1-456-g0de502aa44 (Andrew Morton) [PATCH] raw driver: Kconfig fix
		    | * | | | | | | v2.6.15-rc1-455-ga64882e795 (Dave Jones) [PATCH] ACPI: fix sleeping whilst atomic warnings on resume
		    | * | | | | | | v2.6.15-rc1-454-g66d43e98ea (Haren Myneni) [PATCH] fix in __alloc_bootmem_core() when there is no free page in first node'\''s memory
		    | * | | | | | | v2.6.15-rc1-453-gff9569bc55 (Yasunori Goto) [PATCH] Fix Kconfig of DMA32 for ia64
		    | * | | | | | | v2.6.15-rc1-452-g1393c3edc3 (Nicolas Pitre) [PATCH] input: fix ucb1x00-ts breakage after conversion to dynamic input_dev allocation
		    | * | | | | | | v2.6.15-rc1-451-g68799398ce (Dave Jones) [PATCH] broken cast in parport_pc
		    | * | | | | | | v2.6.15-rc1-450-gbf8d5c52c3 (Keshavamurthy Anil S) [PATCH] kprobes: increment kprobe missed count for multiprobes
		    | * | | | | | | v2.6.15-rc1-449-g00d7c05ab1 (Keshavamurthy Anil S) [PATCH] kprobes: no probes on critical path
		    | * | | | | | | v2.6.15-rc1-448-gcda315aba3 (Matt Domsch) [PATCH] ipmi: fix panic generator ID
		    | * | | | | | | v2.6.15-rc1-447-gdd81540810 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3151) I2C ID renamed to I2C_DRIVERID_INFRARED
		    | * | | | | | | v2.6.15-rc1-446-g3639c8619d (Sascha Sommer) [PATCH] V4L/DVB: (3113) Convert em28xx to use vm_insert_page instead of remap_pfn_range
		    | * | | | | | | v2.6.15-rc1-445-g225a0cb671 (Ricardo Cerqueira) [PATCH] V4L/DVB: (3135) Fix tuner init for Pinnacle PCTV Stereo
		    | * | | | | | | v2.6.15-rc1-444-g674434c691 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 4
		    | * | | | | | | v2.6.15-rc1-443-gafd1a0c9ac (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 3
		    | * | | | | | | v2.6.15-rc1-442-g808824b5f7 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086b) Whitespaces cleanups part 2
		    | * | | | | | | v2.6.15-rc1-441-g9101e6222c (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086a) Whitespaces cleanups part 1
		    | * | | | | | | v2.6.15-rc1-440-g68352e6ee3 (Hugh Dickins) [PATCH] mips: setup_zero_pages count 1
		    | * | | | | | | v2.6.15-rc1-439-g7a4ae749a4 (Pierre Ossman) [PATCH] Add try_to_freeze to kauditd
		    | * | | | | | | v2.6.15-rc1-438-gbf001b2679 (Pekka J Enberg) [PATCH] uml: fix compile error for tt
		    | * | | | | | | v2.6.15-rc1-437-g8140a5005b (John McCutchan) [PATCH] inotify: add two inotify_add_watch flags
		    | * | | | | | | v2.6.15-rc1-436-gb4788f6d55 (Jens Axboe) [PATCH] cciss: double put_disk()
		    | * | | | | | | v2.6.15-rc1-435-gadad0f331f (Keshavamurthy Anil S) [PATCH] kprobes: fix race in aggregate kprobe registration
		    | * | | | | | | v2.6.15-rc1-434-gb88cb42428 (Ingo Molnar) [PATCH] add hlist_replace_rcu()
		    | * | | | | | | v2.6.15-rc1-433-g5650b736ad (Matt Helsley) [PATCH] Add timestamp field to process events
		    | * | | | | | | v2.6.15-rc1-432-g64123fd42c (Matt Helsley) [PATCH] Add getnstimestamp function
		    | * | | | | | | v2.6.15-rc1-431-g894ec8707c (Daniel Drake) [PATCH] Fix listxattr() for generic security attributes
		    | * | | | | | | v2.6.15-rc1-430-gc3f5902325 (Srivatsa Vaddagiri) [PATCH] Fix RCU race in access of nohz_cpu_mask
		    | * | | | | | | v2.6.15-rc1-429-g89d46b8778 (Srivatsa Vaddagiri) [PATCH] Fix bug in RCU torture test
		    | * | | | | | | v2.6.15-rc1-428-gab4720ec76 (Dipankar Sarma) [PATCH] add rcu_barrier() synchronization point
		    | * | | | | | | v2.6.15-rc1-427-g85b8724249 (Andreas Gruenbacher) [PATCH] ext3: fix mount options documentation
		    | * | | | | | | v2.6.15-rc1-426-g6b6a462c4a (Andreas Schwab) [PATCH] KERNELRELEASE depends on CONFIG_LOCALVERSION
		    | * | | | | | | v2.6.15-rc1-425-g82584ef75b (Shaohua Li) [PATCH] x86: fix NMI with CPU hotplug
		    | * | | | | | | v2.6.15-rc1-424-gb3e55c727f (Mao, Bibo) [PATCH] Kprobes: Reference count the modules when probed on it
		    | * | | | | | | v2.6.15-rc1-423-g3fe968f167 (Andrew Morton) [PATCH] blkmtd: use clear_page_dirty()
		    | * | | | | | | v2.6.15-rc1-422-g67121172f9 (Linus Torvalds) Allow arbitrary read-only shared pfn-remapping too
		    | * | | | | | | v2.6.15-rc1-421-g913f2d792f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | | | v2.6.15-rc1-420-gfe3f2053fd (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | | | | v2.6.15-rc1-419-g7fc7e2eeec (Linus Torvalds) Remove (at least temporarily) the "incomplete PFN mapping" support
		    | * | | | | | | v2.6.15-rc1-418-gfb155c1619 (Linus Torvalds) Allow arbitrary shared PFNMAP'\''s
		    | * | | | | | | v2.6.15-rc1-417-ge4f5c82a92 (Mauro Carvalho Chehab) [PATCH] V4L/DVB (3087) fix analog NTSC for pcHDTV 3000
		    | | |_|_|_|_|/  
		    | |/| | | | |   
		    * | | | | | | v2.6.15-rc1-57-g003a20c81e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | | 
		    | * | | | | | v2.6.15-rc1-416-g436b0f76f2 (Linus Torvalds) Linux v2.6.15-rc5 (tag: v2.6.15-rc5)
		    | * | | | | | v2.6.15-rc1-415-g6015d2c4ca (Linus Torvalds) Link USB drivers later in the kernel
		    | * | | | | | v2.6.15-rc1-414-ge3c3374fbf (Linus Torvalds) Make vm_insert_page() available to NVidia module
		    | * | | | | | v2.6.15-rc1-413-g0ceaacc978 (Nick Piggin) [PATCH] Fix up per-cpu page batch sizes
		    | * | | | | | v2.6.15-rc1-412-g9a40525788 (Tejun Heo) [PATCH] libata: fix ata_scsi_pass_thru error handling
		    | | |_|_|_|/  
		    | |/| | | |   
		    * | | | | | v2.6.15-rc1-56-g2fde9901f6 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | 
		    | * | | | | v2.6.15-rc1-411-g3b6efee923 (Trond Myklebust) NFSv4: Fix an Oops in the synchronous write path
		    | * | | | | v2.6.15-rc1-410-g5ba7cc4801 (Trond Myklebust) NFS: Fix post-op attribute revalidation...
		    | * | | | | v2.6.15-rc1-409-gbb713d6d38 (Trond Myklebust) NFS: use set_page_writeback() in the appropriate places
		    | * | | | | v2.6.15-rc1-408-gbb184f3356 (Trond Myklebust) SUNRPC: Fix Oopsable condition in rpc_pipefs
		    | * | | | | v2.6.15-rc1-407-g24aa1fe677 (Trond Myklebust) NFS: Fix a few further cache consistency regressions
		    | * | | | | v2.6.15-rc1-406-g223db122bf (Steve Dickson) NFS: Fix cache consistency regression
		    | * | | | | v2.6.15-rc1-405-gb3c6aeb3ce (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-404-gaf2eb17bac (Linus Torvalds) Add missing "local_irq_enable()" to C2/C3 exit logic
		    | * | | | | v2.6.15-rc1-403-g1b0997f561 (Linus Torvalds) Revert "[SCSI] fix usb storage oops"
		    | * | | | | v2.6.15-rc1-402-g2741049e66 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/jejb/scsi-rc-fixes-2.6
		    | * | | | | v2.6.15-rc1-401-g2a298a35eb (Nick Piggin) [PATCH] Fix TIF_POLLING_NRFLAG in ACPI idle routines
		    | * | | | | v2.6.15-rc1-400-gdeda498710 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-399-gca98f825ea (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | | v2.6.15-rc1-398-gb67c26e4fc (Linus Torvalds) Merge branch '\''upstream'\'' of git://ftp.linux-mips.org/pub/scm/upstream-linus
		    | * | | | | v2.6.15-rc1-397-gc6b79418a4 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | | | v2.6.15-rc1-396-gf327220b14 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | * | | | | v2.6.15-rc1-395-g31b3c31bca (Michael Krufky) [PATCH] V4l/dvb: Fix typo, removing incorrect info from CONFIG_BT848_DVB kconfig entry.
		    | * | | | | v2.6.15-rc1-394-ga72403594a (Mike Isely) [PATCH] V4l/dvb: Restore missing tuner definition for Hauppauge tuner type 0x103
		    | * | | | | v2.6.15-rc1-393-gab60e303cd (Hans Verkuil) [PATCH] V4L/dvb: fix kernel message (print of %s from random pointer)
		    | * | | | | v2.6.15-rc1-392-g3535396d3a (Mauro Carvalho Chehab) [PATCH] V4L/DVB: SCM update
		    | * | | | | v2.6.15-rc1-391-gf05cb3239d (Carlos Silva) [PATCH] DVB: BUDGET CI card depends on STV0297 demodulator.
		    | * | | | | v2.6.15-rc1-390-g48063a75af (Denis Vlasenko) [PATCH] DVB: Fixes ifs in ves1820 set symbolrate().
		    | * | | | | v2.6.15-rc1-389-g1130ca45c7 (Ralph Metzler) [PATCH] DVB: Fix locking to prevent Oops on SMP systems
		    | * | | | | v2.6.15-rc1-388-g9b9225f0f0 (Steven Toth) [PATCH] DVB: Update Steve'\''s email address.
		    | * | | | | v2.6.15-rc1-387-g15ac8e663b (Adrian Bunk) [PATCH] DVB: Small cleanups and CodeStyle fixes
		    | * | | | | v2.6.15-rc1-386-g18e55eea01 (Tim Schmielau) [PATCH] DVB: Include fixes for 2.6.15-rc1 for removing sched.h from module.h
		    | * | | | | v2.6.15-rc1-385-g363bbf42da (Patrick Boettcher) [PATCH] DVB: Fixed incorrect usage at the private state of the dvb-usb-devices
		    | * | | | | v2.6.15-rc1-384-gded9284684 (Andrew de Quincey) [PATCH] DVB: Fix locking problems and code cleanup
		    | * | | | | v2.6.15-rc1-383-g69459f3d2f (Oliver Endriss) [PATCH] DVB: Fixed DiSEqC timing for saa7146-based budget cards
		    | * | | | | v2.6.15-rc1-382-gf95006f895 (Hans Verkuil) [PATCH] V4L: Add workaround for Hauppauge PVR150 with certain NTSC tuner models
		    | * | | | | v2.6.15-rc1-381-g0fe22865dd (Steven Toth) [PATCH] V4L: Fixed eeprom handling for cx88 and added Nova-T PCI model 90003
		    | * | | | | v2.6.15-rc1-380-gbbf7871e1c (Michael H. Schimek) [PATCH] V4L: Fix bttv ioctls VIDIOC_ENUMINPUT, VIDIOCGTUNER, VIDIOC_QUERYCAP
		    | * | | | | v2.6.15-rc1-379-gfd1eab73d5 (Reimar Doeffinger) [PATCH] V4L: Fix crash when not compiled as module
		    | * | | | | v2.6.15-rc1-378-g1bcd2a3671 (Dwaine Garden) [PATCH] V4L: Write cached value to correct register for SECAM
		    | * | | | | v2.6.15-rc1-377-g13c72805b3 (Michael H. Schimek) [PATCH] V4L: Fixes Bttv raw format to fix VIDIOCSPICT ioctl
		    | * | | | | v2.6.15-rc1-376-g943a49027b (Adrian Bunk) [PATCH] V4L: Makes needlessly global code static
		    | * | | | | v2.6.15-rc1-375-g769e24382d (Mauro Carvalho Chehab) [PATCH] V4L: Some funcions now static and I2C hw code for IR
		    | * | | | | v2.6.15-rc1-374-g6f502b8a78 (Mauro Carvalho Chehab) [PATCH] V4L: Enables audio DMA setting on cx88 chips, even when dma not in use
		    | * | | | | v2.6.15-rc1-373-gc87c948ebd (Michael H. Schimek) [PATCH] V4L: Bttv bytes per line fix
		    | * | | | | v2.6.15-rc1-372-g50ab5edc97 (Nickolay V. Shmyrev) [PATCH] V4L: Fix read() bugs in bttv driver
		    | * | | | | v2.6.15-rc1-371-g3b86b9999d (Mauro Carvalho Chehab) [PATCH] V4L: Removed audio DMA enabling from cx88-core
		    | * | | | | v2.6.15-rc1-370-g53a7338af6 (Ian Pickworth) [PATCH] V4L: Fixes nicam sound
		    | * | | | | v2.6.15-rc1-369-g3ca0ea9806 (Steven Toth) [PATCH] V4L: tveeprom MAC address parsing/cleanup
		    | * | | | | v2.6.15-rc1-368-g759324c3c4 (Steven Toth) [PATCH] V4: Include comments for DVB models and includes missing ones
		    | * | | | | v2.6.15-rc1-367-g97cb445df6 (Luiz Capitulino) [PATCH] V4L: Fixes warning at bttv-driver.c
		    | * | | | | v2.6.15-rc1-366-gf5b974cb16 (Ricardo Cerqueira) [PATCH] V4L: Fix hotplugging issues with saa7134
		    | * | | | | v2.6.15-rc1-365-g938606b02b (Sigmund Augdal Helberg) [PATCH] V4L: Fixes maximum number of VBI devices
		    | * | | | | v2.6.15-rc1-364-gdb1d1d57e9 (David Howells) [PATCH] Keys: Fix permissions check for update vs add
		    | * | | | | v2.6.15-rc1-363-g5c72c34371 (Eugene Surovegin) [PATCH] ppc32: fix treeboot image entrypoint
		    | * | | | | v2.6.15-rc1-362-g42ea0d0378 (Vitaly Bordug) [PATCH] ppc32: Fix incorrect PCI frequency value
		    | * | | | | v2.6.15-rc1-361-g00c1bd54d8 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6
		    | | |_|_|/  
		    | |/| | |   
		    * | | | | v2.6.15-rc1-17-ge538af42e4 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | 
		    | * | | | v2.6.15-rc1-360-g5666c0947e (Linus Torvalds) Linux v2.6.15-rc4 (tag: v2.6.15-rc4)
		    | * | | | v2.6.15-rc1-359-gd2149b5423 (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-358-g25741b3e43 (Steve French) [CIFS] For previous fix, mode on mkdir needed S_IFDIR left out.
		    | * | | | v2.6.15-rc1-357-g2a138ebb01 (Steve French) [CIFS] Missing parenthesis and typo in previous fix
		    | * | | | v2.6.15-rc1-356-g606c0dafbe (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-355-g6ab16d2495 (Steve French) [CIFS] Fix umount --force to wake up the pending response queue, not just the request queue. Also periodically wakeup response_q so threads can check if stuck requests have timed out. Workaround Windows server illegal smb length on transact2 findfirst response.
		    | * | | | v2.6.15-rc1-354-g6473a559c3 (Steve French) [CIFS] Fix missing permission check on setattr when noperm mount option is disabled.  Also set mode, uid, gid better on mkdir and create for the case when Unix Extensions is not enabled and setuids is enabled. This is necessary to fix the hole in which chown could be allowed for non-root users in some cases if root mounted, and also to display the mode and uid properly in some cases.
		    | * | | | v2.6.15-rc1-353-g3abb92722a (Steve French) [CIFS] When file is deleted locally but later recreated on the server fix cifs negative dentries so they are freed faster (not requiring umount or readdir e.g.) so the client recognizes the new file on the server more quickly.
		    | * | | | v2.6.15-rc1-352-g458af5439f (Adrian Bunk) [PATCH] drivers/scsi/dpt_i2o.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-351-g2012a116d9 (Adrian Bunk) [PATCH] drivers/infiniband/core/mad.c: fix use-after-release case
		    | * | | | v2.6.15-rc1-350-g16a6317331 (Adrian Bunk) [PATCH] drivers/message/i2o/pci.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-349-g42aacfba6c (Linus Torvalds) Merge branch '\''drm-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-348-gb3eb67a2ab (Trond Myklebust) SUNRPC: Funny looking code in __rpc_purge_upcall
		    | * | | | v2.6.15-rc1-347-gb37b03b705 (Trond Myklebust) NFS: Fix a spinlock recursion inside nfs_update_inode()
		    | * | | | v2.6.15-rc1-346-gff6040667a (Trond Myklebust) NFSv4: Fix typo in lock caching
		    | * | | | v2.6.15-rc1-345-g36f20c6df7 (Trond Myklebust) NFSv4: Fix buggy nfs_wait_on_sequence()
		    | * | | | v2.6.15-rc1-344-gaf95598744 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | v2.6.15-rc1-343-g4ad5bd2568 (Linus Torvalds) Merge git://oss.sgi.com:8090/oss/git/xfs-2.6
		    | * | | | v2.6.15-rc1-342-gcd0cca7bf5 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-341-g6d9885a8ce (Jasper Spaans) [PATCH] fbcon: fix obvious bug in fbcon logo rotation code
		    | * | | | v2.6.15-rc1-340-g33bc227e4e (Linus Torvalds) Merge branch '\''drm-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-339-g569cfaadb0 (Nicolas Kaiser) [PATCH] usb serial: remove redundant include
		    | * | | | v2.6.15-rc1-338-g8dd396ec7b (Randy Dunlap) [PATCH] USB: kernel-doc for linux/usb.h
		    | * | | | v2.6.15-rc1-337-g63dc3ff3e0 (David Härdeman) [PATCH] USB: fix USB key generates ioctl_internal_command errors issue
		    | * | | | v2.6.15-rc1-336-g21b1861fb2 (David Brownell) [PATCH] USB: ohci, move ppc asic tweaks nearer pci
		    | * | | | v2.6.15-rc1-335-g188075211c (David Brownell) [PATCH] USB: EHCI updates split init/reinit logic for resume
		    | * | | | v2.6.15-rc1-334-gabcc944806 (David Brownell) [PATCH] USB: EHCI updates mostly whitespace cleanups
		    | * | | | v2.6.15-rc1-333-gf03c17fc9a (David Brownell) [PATCH] USB: EHCI updates
		    | * | | | v2.6.15-rc1-332-gb4723ae3cc (Ian Abbott) [PATCH] USB: ftdi_sio: new IDs for KOBIL devices
		    | * | | | v2.6.15-rc1-331-g0b67ba6360 (Damian Wrobel) [PATCH] USB: SN9C10x driver - bad page state fix
		    | * | | | v2.6.15-rc1-330-gcac1a29346 (Daniel Marjamäki) [PATCH] PCI: direct.c: DBG
		    | * | | | v2.6.15-rc1-329-gf366633fc3 (Randy Dunlap) [PATCH] PCI: kernel-doc fix for pci-acpi.c
		    | * | | | v2.6.15-rc1-328-ged6d14f976 (Rajesh Shah) [PATCH] PCI: remove bogus resource collision error
		    | * | | | v2.6.15-rc1-327-g5a49f2036a (Rajesh Shah) [PATCH] PCI Express Hotplug: clear sticky power-fault bit
		    | * | | | v2.6.15-rc1-326-gdcb890749b (Daniel Marjamäkia) [PATCH] PCI: trivial printk updates in common.c
		    | * | | | v2.6.15-rc1-325-g657a19ebb7 (Eugeniy Meshcheryakov) [PATCH] hwmon: hdaps missing an axis
		    | * | | | v2.6.15-rc1-324-g07eab46db7 (Jean Delvare) [PATCH] hwmon: Fix missing it87 fan div init
		    | * | | | v2.6.15-rc1-323-gd0d3cd6965 (Jean Delvare) [PATCH] hwmon: Fix lm78 VID conversion
		    | * | | | v2.6.15-rc1-322-g2723ab91cb (Yuan Mu) [PATCH] hwmon: Fix missing boundary check when setting W83627THF in0 limits
		    | * | | | v2.6.15-rc1-321-g1adc123079 (Josh Boyer) [PATCH] Add more SCM trees to MAINTAINERS
		    | * | | | v2.6.15-rc1-320-g50306fb539 (Jody McIntyre) [PATCH] Clarify T: field in MAINTAINERS
		    | * | | | v2.6.15-rc1-319-g2c560ace15 (Josh Boyer) [PATCH] MTD git tree location added to MAINTAINERS
		    | * | | | v2.6.15-rc1-318-g2b08c8d046 (Alan Stern) [PATCH] Small fixes to driver core
		    | * | | | v2.6.15-rc1-317-g133747e8d1 (Olaf Rempel) [BRIDGE]: recompute features when adding a new device
		    | * | | | v2.6.15-rc1-316-gde919820cf (Benoit Boissinot) [NETFILTER]: ip_conntrack_netlink.c needs linux/interrupt.h
		    | * | | | v2.6.15-rc1-315-g479ef592f3 (Oleg Drokin) [PATCH] 32bit integer overflow in invalidate_inode_pages2()
		    | * | | | v2.6.15-rc1-314-g02b7068221 (Andrew Morton) [PATCH] jffs2 debug gcc-2.9x fix
		    | * | | | v2.6.15-rc1-313-g5e391dc9e3 (David Gibson) [PATCH] powerpc: fix for hugepage areas straddling 4GB boundary
		    | * | | | v2.6.15-rc1-312-ge9b15b54d3 (Benjamin Herrenschmidt) [PATCH] Fix crash in unregister_console()
		    | * | | | v2.6.15-rc1-311-g962b564cf1 (Oleg Nesterov) [PATCH] fix do_wait() vs exec() race
		    | * | | | v2.6.15-rc1-310-g8bf1101bd5 (Jim Keniston) [PATCH] kprobes: Fix return probes on sys_execve
		    | * | | | v2.6.15-rc1-309-g7c72aaf296 (Hugh Dickins) [PATCH] mm: fill arch atomic64 gaps
		    | * | | | v2.6.15-rc1-308-g7ce774b480 (Hugh Dickins) [PATCH] mm: powerpc init_mm without ptlock
		    | * | | | v2.6.15-rc1-307-g01edcd891c (Hugh Dickins) [PATCH] mm: powerpc ptlock comments
		    | * | | | v2.6.15-rc1-306-gcc3327e7df (Hugh Dickins) [PATCH] mm: unbloat get_futex_key
		    | * | | | v2.6.15-rc1-305-g7b6ac9dffe (Hugh Dickins) [PATCH] mm: update split ptlock Kconfig
		    | * | | | v2.6.15-rc1-304-gc101e77301 (Andrew Morton) [PATCH] revert floppy-fix-read-only-handling
		    | * | | | v2.6.15-rc1-303-gc2b5a251b9 (Matthew Wilcox) [PATCH] Check the irq number is within bounds
		    | * | | | v2.6.15-rc1-302-g2d0ebb3603 (Linus Torvalds) Revert "[NET]: Shut up warnings in net/core/flow.c"
		    | * | | | v2.6.15-rc1-301-g1778d55edb (Linus Torvalds) compat-ioctl.c: fix compile with no CONFIG_JBD
		    | * | | | v2.6.15-rc1-300-gac3461ad63 (Linus Torvalds) Fix up GFP_ZONEMASK for GFP_DMA32 usage
		    | * | | | v2.6.15-rc1-299-g4b4a27dff4 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * | | | v2.6.15-rc1-298-ge6d184e331 (Neil Horman) [NET]: Fix ifenslave to not fail on lack of IP information
		    | * | | | v2.6.15-rc1-297-g00cb277a4a (Pablo Neira Ayuso) [NETFILTER] ctnetlink: Fix refcount leak ip_conntrack/nat_proto
		    | * | | | v2.6.15-rc1-296-g0ff60a4567 (Jamal Hadi Salim) [IPV4]: Fix secondary IP addresses after promotion
		    | * | | | v2.6.15-rc1-295-gc27bd492fd (Herbert Xu) [NETLINK]: Use tgid instead of pid for nlmsg_pid
		    | * | | | v2.6.15-rc1-294-gaf2b4079ab (Russell King) [NET]: Shut up warnings in net/core/flow.c
		    | * | | | v2.6.15-rc1-293-gb3a5225f31 (Roman Zippel) [PATCH] prefer pkg-config for the QT check
		    | * | | | v2.6.15-rc1-292-g7692c5dd48 (Jonathan E Brassow) [PATCH] device-mapper raid1: drop mark_region spinlock fix
		    | * | | | v2.6.15-rc1-291-g233886dd32 (jblunck@suse.de) [PATCH] device-mapper snapshot: bio_list fix
		    | * | | | v2.6.15-rc1-290-g640eb3b045 (Stefan Bader) [PATCH] device-mapper dm-mpath: endio spinlock fix
		    | * | | | v2.6.15-rc1-289-g0e56822d30 (Alasdair G Kergon) [PATCH] device-mapper: mirror log bitset fix
		    | * | | | v2.6.15-rc1-288-gc4cc66351a (Alasdair G Kergon) [PATCH] device-mapper: list_versions fix
		    | * | | | v2.6.15-rc1-287-gb6fcc80d03 (Kiyoshi Ueda) [PATCH] device-mapper dm-ioctl: missing put in table load error case
		    | * | | | v2.6.15-rc1-286-g98766fbe60 (Randy Dunlap) [PATCH] kernel Doc/ URL corrections
		    | * | | | v2.6.15-rc1-285-g6c52f1377d (Dave Jones) [PATCH] dell_rbu driver depends on x86[64]
		    | * | | | v2.6.15-rc1-284-g79e448bf2d (Matthew Dobson) [PATCH] Fix a bug in scsi_get_command
		    | * | | | v2.6.15-rc1-283-ge738cf6d03 (Grant Coady) [PATCH] cpufreq: silence cpufreq for UP
		    | * | | | v2.6.15-rc1-282-g0bd0f9fb19 (Eric Paris) [PATCH] hugetlb: fix race in set_max_huge_pages for multiple updaters of nr_huge_pages
		    | * | | | v2.6.15-rc1-281-g5ef897c71a (Antonino A. Daplas) [PATCH] vgacon: Fix usage of stale height value on vc initialization
		    | * | | | v2.6.15-rc1-280-gb4627dea03 (Antonino A. Daplas) [PATCH] fbcon: Console Rotation - Fix wrong shift calculation
		    | * | | | v2.6.15-rc1-279-g74a8a65c52 (David Gibson) [PATCH] Fix hugetlbfs_statfs() reporting of block limits
		    | * | | | v2.6.15-rc1-278-g86e07ce71a (David Gibson) [PATCH] Fix error handling with put_compat_statfs()
		    | * | | | v2.6.15-rc1-277-gf3d48f0373 (Hugh Dickins) [PATCH] unpaged: fix sound Bad page states
		    | * | | | v2.6.15-rc1-276-g0b0db14c53 (Hugh Dickins) [PATCH] unpaged: copy_page_range vma
		    | * | | | v2.6.15-rc1-275-g689bcebfda (Hugh Dickins) [PATCH] unpaged: PG_reserved bad_page
		    | * | | | v2.6.15-rc1-274-gf57e88a8d8 (Hugh Dickins) [PATCH] unpaged: ZERO_PAGE in VM_UNPAGED
		    | * | | | v2.6.15-rc1-273-gee498ed730 (Hugh Dickins) [PATCH] unpaged: anon in VM_UNPAGED
		    | * | | | v2.6.15-rc1-272-g920fc356f5 (Hugh Dickins) [PATCH] unpaged: COW on VM_UNPAGED
		    | * | | | v2.6.15-rc1-271-g101d2be764 (Hugh Dickins) [PATCH] unpaged: VM_NONLINEAR VM_RESERVED
		    | * | | | v2.6.15-rc1-270-g0b14c179a4 (Hugh Dickins) [PATCH] unpaged: VM_UNPAGED
		    | * | | | v2.6.15-rc1-269-g664beed019 (Hugh Dickins) [PATCH] unpaged: unifdefed PageCompound
		    | * | | | v2.6.15-rc1-268-g1cdca61bf8 (Hugh Dickins) [PATCH] unpaged: sound nopage get_page
		    | * | | | v2.6.15-rc1-267-g83e9b7e929 (Hugh Dickins) [PATCH] unpaged: private write VM_RESERVED
		    | * | | | v2.6.15-rc1-266-ged5297a940 (Hugh Dickins) [PATCH] unpaged: get_user_pages VM_RESERVED
		    | * | | | v2.6.15-rc1-265-gaa1a64ee12 (Jeff Dike) [PATCH] uml: eliminate use of libc PAGE_SIZE
		    | * | | | v2.6.15-rc1-264-g17d469715c (Jeff Dike) [PATCH] uml: properly invoke x86_64 system calls
		    | * | | | v2.6.15-rc1-263-ge23181deec (Jeff Dike) [PATCH] uml: eliminate anonymous union and clean up symlink lossage
		    | * | | | v2.6.15-rc1-262-g39d730ab87 (Jeff Dike) [PATCH] uml: eliminate use of local in clone stub
		    | * | | | v2.6.15-rc1-261-g18317ab0ca (Richard Knutsson) [PATCH] net: Fix compiler-error on dgrs.c when !CONFIG_PCI
		    | * | | | v2.6.15-rc1-260-g989e4d6cbc (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/scjody/ieee1394
		    | * | | | v2.6.15-rc1-259-g5ea8051a23 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | | v2.6.15-rc1-258-g66b5920f61 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-257-g49bd96c2ca (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | * | | | v2.6.15-rc1-256-g8ad9ebb391 (Jens Axboe) [PATCH] as-iosched: remove state assertion in as_add_request()
		    | * | | | v2.6.15-rc1-255-gf9e6bfa141 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davej/agpgart
		    | * | | | v2.6.15-rc1-254-g1a324727ca (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | v2.6.15-rc1-253-gdb93a82fa9 (Dmitry Torokhov) [PATCH] Fix an OOPS is CinergyT2
		    | * | | | v2.6.15-rc1-252-g9e18fcdd34 (Andi Kleen) [PATCH] Remove compat ioctl semaphore
		    | * | | | v2.6.15-rc1-251-ge6c667592e (Jacob.Shin@amd.com) [PATCH] Fix x86_64/msr.h interface to agree with i386/msr.h
		    | * | | | v2.6.15-rc1-250-gfbe83e209a (Ashok Raj) [PATCH] Register disabled CPUs
		    | * | | | v2.6.15-rc1-249-gd7169160bb (Andi Kleen) [PATCH] i386: Use bigsmp for > 8 core Opteron systems
		    | * | | | v2.6.15-rc1-248-g252ec9e28f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/sfrench/cifs-2.6
		    | * | | | v2.6.15-rc1-247-gd4892279d7 (Dmitry Torokhov) Fix missing initialization in ir-kbd-gpio.c
		    | * | | | v2.6.15-rc1-246-gd271d1c221 (Dmitry Torokhov) Fix an OOPS when initializing IR remote on saa7134
		    | * | | | v2.6.15-rc1-245-g9e50afd0cb (Dmitry Torokhov) Input: make serio and gameport more swsusp friendly
		    | * | | | v2.6.15-rc1-244-gbd0ef2356c (Dmitry Torokhov) Input: handle failures in input_register_device()
		    | * | | | v2.6.15-rc1-243-ge597f0c80d (Dmitry Torokhov) Input: uinput - don'\''t use "interruptible" in FF code
		    | * | | | v2.6.15-rc1-242-g59c7c0377e (Dmitry Torokhov) Input: uinput - add UI_SET_SWBIT ioctl
		    | * | | | v2.6.15-rc1-241-g29506415a0 (Dmitry Torokhov) Input: uinput - convert to dynalloc allocation
		    | * | | | v2.6.15-rc1-240-ge753b650e1 (Miloslav Trmac) Input: wistron - disable wifi/bluetooth on suspend
		    | * | | | v2.6.15-rc1-239-ga5b0cc80bc (Dmitry Torokhov) Input: wistron - add PM support
		    | * | | | v2.6.15-rc1-238-g22a397e2c1 (Dmitry Torokhov) Input: wistron - convert to dynamic input_dev allocation
		    | * | | | v2.6.15-rc1-237-g84b256a663 (Bernhard Rosenkraenzer) Input: wistron - add support for Acer Aspire 1500 notebooks
		    | * | | | v2.6.15-rc1-236-ge9fb028ea2 (Andrew Morton) Input: wistron - disable for x86_64
		    | * | | | v2.6.15-rc1-235-g5fc1468029 (Dmitry Torokhov) Input: add Wistron driver
		    | * | | | v2.6.15-rc1-234-g0d4c859734 (Dmitry Torokhov) Input: atkbd - speed up setting leds/repeat state
		    | | |_|/  
		    | |/| |   
		    * | | | v2.6.15-rc1-14-g4af452bd03 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-233-g3bedff1d73 (Linus Torvalds) Linux v2.6.15-rc2 (tag: v2.6.15-rc2)
		    | * | | v2.6.15-rc1-232-g44779149e9 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-231-g8ee3f40267 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | v2.6.15-rc1-230-g3b762d321a (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-drvmodel
		    | * | | v2.6.15-rc1-229-g29ac878a71 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | v2.6.15-rc1-228-g54c4e6b5fe (Paul Mackerras) powerpc: Fix bug in timebase synchronization on 32-bit SMP powermac
		    | * | | v2.6.15-rc1-227-g0212ddd839 (Paul Mackerras) powerpc: Merge spinlock.h
		    | * | | v2.6.15-rc1-226-g21a6290220 (Paul Mackerras) powerpc: move include/asm-ppc64/ptrace-common.h to arch/powerpc/kernel
		    | * | | v2.6.15-rc1-225-gf8ef270596 (Paul Mackerras) powerpc: Merge pci.h
		    | * | | v2.6.15-rc1-224-g047ea78465 (Paul Mackerras) powerpc: Trivially merge several headers from asm-ppc64 to asm-powerpc
		    | * | | v2.6.15-rc1-223-g800fc3eeb0 (David Gibson) [PATCH] powerpc: Remove imalloc.h
		    | * | | v2.6.15-rc1-222-g0e6850f615 (Paul Mackerras) Merge branch '\''mymerge'\'' of ssh://ozlabs.org/home/sfr/kernel-sfr
		    | * | | v2.6.15-rc1-221-ge53566409c (Benjamin Herrenschmidt) [PATCH] powerpc: Fix setting MPIC priority
		    * | | | v2.6.15-rc1-13-g625876f32e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-220-gb286e39207 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-219-gbcb6ad1f5a (David S. Miller) [COMPAT]: EXT3_IOC_SETVERSION is _IOW() not _IOR().
		    | * | | v2.6.15-rc1-218-g9b152d53b7 (Linus Torvalds) Merge branch '\''for-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | v2.6.15-rc1-217-g62ae144f56 (Linus Torvalds) Merge branch '\''parisc'\'' of master.kernel.org:/pub/scm/linux/kernel/git/kyle/parisc-2.6
		    | * | | v2.6.15-rc1-216-gbcd039b230 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://brick.kernel.dk/data/git/linux-2.6-block
		    | * | |   v2.6.15-rc1-215-ge67b23c71c (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | |\ \ \  
		    | * | | | v2.6.15-rc1-214-gd4bf205305 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * | | | v2.6.15-rc1-213-g8907e94be2 (Greg Kroah-Hartman) [PATCH] update Documentation/00-INDEX
		    | * | | | v2.6.15-rc1-212-gd36cc9d081 (Greg Kroah-Hartman) [PATCH] Add HOWTO do kernel development document to the Documentation directory
		    | * | | | v2.6.15-rc1-211-g6fb0425b99 (Jody McIntyre) [PATCH] Add SCM info to MAINTAINERS
		    | * | | | v2.6.15-rc1-210-gcdf2c465f0 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | | |/ /  
		    | |/| |   
		    * | | |   v2.6.15-rc1-12-gc902f981b7 (Jeff Garzik) Merge branch '\''upstream-fixes'\'' (Draft #1 Merge)
		    |\ \ \ \  
		    | | |/ /  
		    | |/| |   
		    | * | | v2.6.15-rc1-223-gf7492f17f2 (Jeff Garzik) [wireless hermes] build fix
		    | * | | v2.6.15-rc1-222-g51c83a946d (Jeff Garzik) Merge branch '\''upstream-fixes'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    * | | | v2.6.15-rc1-11-g97bae8dc96 (Jeff Garzik) Merge branch '\''upstream-fixes'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-221-gcea00da397 (Andrew Morton) [PATCH] git-netdev-all-ieee80211_get_payload-warning-fix
		    | * | | v2.6.15-rc1-220-gc5b42f343d (Gabriel A. Devenyi) [PATCH] drivers/net/wireless/hermes.c unsigned int comparision
		    | * | | v2.6.15-rc1-219-gcbf7c42b72 (Roger While) [PATCH] prism54 : Remove extraneous udelay/register read
		    | * | | v2.6.15-rc1-218-g3445470932 (Ralf Baechle) [PATCH] SAA9730: Add missing header bits.
		    | * | | v2.6.15-rc1-217-g0c0abbc580 (Ralf Baechle) [PATCH] au1000_eth: Include <linux/config.h>
		    | * | | v2.6.15-rc1-216-g70f1e002cf (Ralf Baechle) [PATCH] IOC3: Replace obsolete PCI API
		    | * | | v2.6.15-rc1-215-g620d9aa95b (John W. Linville) [PATCH] i82593.h: make header comment GPL-compatible
		    | * | | v2.6.15-rc1-214-g2afecc047e (Jesse Brandeburg) [PATCH] e100: re-enable microcode with more useful defaults
		    | * | | v2.6.15-rc1-213-gf1b8c63ef4 (Jeff Garzik) Merge branch '\''halasa-hdlc'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    | * | | v2.6.15-rc1-212-g9724212646 (Jeff Garzik) Merge branch '\''for-jeff'\'' of git://electric-eye.fr.zoreil.com/home/romieu/linux-2.6
		    | * | | v2.6.15-rc1-211-ge52542443a (Russell King) [PATCH] smc91x: fix bank mismatch
		    | * | | v2.6.15-rc1-210-g5d0571d915 (Nicolas Pitre) [PATCH] smc91x: fix one source of spurious interrupts
		    | |/ /  
		    * | | v2.6.15-rc1-6-g638cbac8de (Jeff Garzik) Merge branch '\''master'\'' (Incremental Merge #2)
		    |\| | 
		    | * | v2.6.15-rc1-209-gfc71fe40d2 (Martin Schwidefsky) [PATCH] s390: fix class_device_create calls in 3270 the driver (Merge Base, Alt Merge Base #2, Draft #2 Origin, Draft #1 Origin)
		    * | | v2.6.15-rc1-5-gf055408957 (Jeff Garzik) Merge branch '\''master'\'' (Initial Merge)
		    |\| | 
		    | |/  
		    |/|   
		    | * v2.6.15-rc1-138-g4060994c3e (Linus Torvalds) Merge x86-64 update from Andi (Alt Merge Base #1)
		    |/  
		    * v2.6.15-rc1 (Linus Torvalds) Linux v2.6.15-rc1 (Common Ancestor, Adapted Backport #1 Origin, tag: v2.6.15-rc1)
	EOF

	test_cmp expect.$f out
'
test_expect_success LIVE "($live/$at graph=$do_usegraph) full format" '
	f=full &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f <<-EOF &&
		commit ff7eba15ae65e4299fd9e0fbf067477ce6b43d91
		Merge: fed954dafc 3c92cae74b
		Author: Jeff Garzik <jgarzik@pobox.com>
		Date:   Tue Dec 13 00:01:02 2005 -0500

		    Merge branch '\''e1000'\''

		Merge graph:
		    *   v2.6.15-rc1-79-gff7eba15ae (Jeff Garzik) Merge branch '\''e1000'\'' (This Commit)
		    |\  
		    | *   v2.6.15-rc1-215-g3c92cae74b (Jeff Garzik) Merge branch '\''master'\'' (Branch)
		    | |\  
		    | * \   v2.6.15-rc1-214-gfd8a882b61 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \  
		    | * \ \   v2.6.15-rc1-213-gc8a4f06e4b (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \  
		    | * | | | v2.6.15-rc1-212-g4ab4326779 (Jeff Garzik) Merge branch '\''master'\''
		    | * | | |   v2.6.15-rc1-211-g30765528d1 (Jeff Garzik) Merge branch '\''master'\''
		    | |\ \ \ \  
		    | * \ \ \ \   v2.6.15-rc1-210-ge1d7a2de6c (Jeff Garzik) Merge branch '\''linville-e1000'\'' of git://git.tuxdriver.com/git/netdev-jwl (Adapted Backport #1 Merge)
		    | |\ \ \ \ \  
		    | | * | | | | 6b27adb607 (John W. Linville) [PATCH] e1000: zero-out pointers in e1000_free_desc_rings
		    | | * | | | | e98fc4aae1 (John W. Linville) [PATCH] e1000: avoid leak when e1000_setup_loopback_test fails
		    * | | | | | | v2.6.15-rc1-78-gfed954dafc (Stephen Hemminger) [PATCH] sky2: version 0.10 (Merge Head)
		    * | | | | | |   v2.6.15-rc1-58-gb1086eef81 (Jeff Garzik) Merge branch '\''master'\'' (Draft #2 Merge)
		    |\ \ \ \ \ \ \  
		    | * | | | | | | v2.6.15-rc1-459-g49d7bc6428 (Linus Torvalds) Revert revert of "[SCSI] fix usb storage oops"
		    | * | | | | | | v2.6.15-rc1-458-g5036805be7 (NeilBrown) [PATCH] md: use correct size of raid5 stripe cache when measuring how full it is
		    | * | | | | | | v2.6.15-rc1-457-g3795bb0fc5 (NeilBrown) [PATCH] md: fix a use-after-free bug in raid1
		    | * | | | | | | v2.6.15-rc1-456-g0de502aa44 (Andrew Morton) [PATCH] raw driver: Kconfig fix
		    | * | | | | | | v2.6.15-rc1-455-ga64882e795 (Dave Jones) [PATCH] ACPI: fix sleeping whilst atomic warnings on resume
		    | * | | | | | | v2.6.15-rc1-454-g66d43e98ea (Haren Myneni) [PATCH] fix in __alloc_bootmem_core() when there is no free page in first node'\''s memory
		    | * | | | | | | v2.6.15-rc1-453-gff9569bc55 (Yasunori Goto) [PATCH] Fix Kconfig of DMA32 for ia64
		    | * | | | | | | v2.6.15-rc1-452-g1393c3edc3 (Nicolas Pitre) [PATCH] input: fix ucb1x00-ts breakage after conversion to dynamic input_dev allocation
		    | * | | | | | | v2.6.15-rc1-451-g68799398ce (Dave Jones) [PATCH] broken cast in parport_pc
		    | * | | | | | | v2.6.15-rc1-450-gbf8d5c52c3 (Keshavamurthy Anil S) [PATCH] kprobes: increment kprobe missed count for multiprobes
		    | * | | | | | | v2.6.15-rc1-449-g00d7c05ab1 (Keshavamurthy Anil S) [PATCH] kprobes: no probes on critical path
		    | * | | | | | | v2.6.15-rc1-448-gcda315aba3 (Matt Domsch) [PATCH] ipmi: fix panic generator ID
		    | * | | | | | | v2.6.15-rc1-447-gdd81540810 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3151) I2C ID renamed to I2C_DRIVERID_INFRARED
		    | * | | | | | | v2.6.15-rc1-446-g3639c8619d (Sascha Sommer) [PATCH] V4L/DVB: (3113) Convert em28xx to use vm_insert_page instead of remap_pfn_range
		    | * | | | | | | v2.6.15-rc1-445-g225a0cb671 (Ricardo Cerqueira) [PATCH] V4L/DVB: (3135) Fix tuner init for Pinnacle PCTV Stereo
		    | * | | | | | | v2.6.15-rc1-444-g674434c691 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 4
		    | * | | | | | | v2.6.15-rc1-443-gafd1a0c9ac (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086c) Whitespaces cleanups part 3
		    | * | | | | | | v2.6.15-rc1-442-g808824b5f7 (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086b) Whitespaces cleanups part 2
		    | * | | | | | | v2.6.15-rc1-441-g9101e6222c (Mauro Carvalho Chehab) [PATCH] V4L/DVB: (3086a) Whitespaces cleanups part 1
		    | * | | | | | | v2.6.15-rc1-440-g68352e6ee3 (Hugh Dickins) [PATCH] mips: setup_zero_pages count 1
		    | * | | | | | | v2.6.15-rc1-439-g7a4ae749a4 (Pierre Ossman) [PATCH] Add try_to_freeze to kauditd
		    | * | | | | | | v2.6.15-rc1-438-gbf001b2679 (Pekka J Enberg) [PATCH] uml: fix compile error for tt
		    | * | | | | | | v2.6.15-rc1-437-g8140a5005b (John McCutchan) [PATCH] inotify: add two inotify_add_watch flags
		    | * | | | | | | v2.6.15-rc1-436-gb4788f6d55 (Jens Axboe) [PATCH] cciss: double put_disk()
		    | * | | | | | | v2.6.15-rc1-435-gadad0f331f (Keshavamurthy Anil S) [PATCH] kprobes: fix race in aggregate kprobe registration
		    | * | | | | | | v2.6.15-rc1-434-gb88cb42428 (Ingo Molnar) [PATCH] add hlist_replace_rcu()
		    | * | | | | | | v2.6.15-rc1-433-g5650b736ad (Matt Helsley) [PATCH] Add timestamp field to process events
		    | * | | | | | | v2.6.15-rc1-432-g64123fd42c (Matt Helsley) [PATCH] Add getnstimestamp function
		    | * | | | | | | v2.6.15-rc1-431-g894ec8707c (Daniel Drake) [PATCH] Fix listxattr() for generic security attributes
		    | * | | | | | | v2.6.15-rc1-430-gc3f5902325 (Srivatsa Vaddagiri) [PATCH] Fix RCU race in access of nohz_cpu_mask
		    | * | | | | | | v2.6.15-rc1-429-g89d46b8778 (Srivatsa Vaddagiri) [PATCH] Fix bug in RCU torture test
		    | * | | | | | | v2.6.15-rc1-428-gab4720ec76 (Dipankar Sarma) [PATCH] add rcu_barrier() synchronization point
		    | * | | | | | | v2.6.15-rc1-427-g85b8724249 (Andreas Gruenbacher) [PATCH] ext3: fix mount options documentation
		    | * | | | | | | v2.6.15-rc1-426-g6b6a462c4a (Andreas Schwab) [PATCH] KERNELRELEASE depends on CONFIG_LOCALVERSION
		    | * | | | | | | v2.6.15-rc1-425-g82584ef75b (Shaohua Li) [PATCH] x86: fix NMI with CPU hotplug
		    | * | | | | | | v2.6.15-rc1-424-gb3e55c727f (Mao, Bibo) [PATCH] Kprobes: Reference count the modules when probed on it
		    | * | | | | | | v2.6.15-rc1-423-g3fe968f167 (Andrew Morton) [PATCH] blkmtd: use clear_page_dirty()
		    | * | | | | | | v2.6.15-rc1-422-g67121172f9 (Linus Torvalds) Allow arbitrary read-only shared pfn-remapping too
		    | * | | | | | | v2.6.15-rc1-421-g913f2d792f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | | | v2.6.15-rc1-420-gfe3f2053fd (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | | | | v2.6.15-rc1-419-g7fc7e2eeec (Linus Torvalds) Remove (at least temporarily) the "incomplete PFN mapping" support
		    | * | | | | | | v2.6.15-rc1-418-gfb155c1619 (Linus Torvalds) Allow arbitrary shared PFNMAP'\''s
		    | * | | | | | | v2.6.15-rc1-417-ge4f5c82a92 (Mauro Carvalho Chehab) [PATCH] V4L/DVB (3087) fix analog NTSC for pcHDTV 3000
		    | | |_|_|_|_|/  
		    | |/| | | | |   
		    * | | | | | | v2.6.15-rc1-57-g003a20c81e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | | 
		    | * | | | | | v2.6.15-rc1-416-g436b0f76f2 (Linus Torvalds) Linux v2.6.15-rc5 (tag: v2.6.15-rc5)
		    | * | | | | | v2.6.15-rc1-415-g6015d2c4ca (Linus Torvalds) Link USB drivers later in the kernel
		    | * | | | | | v2.6.15-rc1-414-ge3c3374fbf (Linus Torvalds) Make vm_insert_page() available to NVidia module
		    | * | | | | | v2.6.15-rc1-413-g0ceaacc978 (Nick Piggin) [PATCH] Fix up per-cpu page batch sizes
		    | * | | | | | v2.6.15-rc1-412-g9a40525788 (Tejun Heo) [PATCH] libata: fix ata_scsi_pass_thru error handling
		    | | |_|_|_|/  
		    | |/| | | |   
		    * | | | | | v2.6.15-rc1-56-g2fde9901f6 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | | 
		    | * | | | | v2.6.15-rc1-411-g3b6efee923 (Trond Myklebust) NFSv4: Fix an Oops in the synchronous write path
		    | * | | | | v2.6.15-rc1-410-g5ba7cc4801 (Trond Myklebust) NFS: Fix post-op attribute revalidation...
		    | * | | | | v2.6.15-rc1-409-gbb713d6d38 (Trond Myklebust) NFS: use set_page_writeback() in the appropriate places
		    | * | | | | v2.6.15-rc1-408-gbb184f3356 (Trond Myklebust) SUNRPC: Fix Oopsable condition in rpc_pipefs
		    | * | | | | v2.6.15-rc1-407-g24aa1fe677 (Trond Myklebust) NFS: Fix a few further cache consistency regressions
		    | * | | | | v2.6.15-rc1-406-g223db122bf (Steve Dickson) NFS: Fix cache consistency regression
		    | * | | | | v2.6.15-rc1-405-gb3c6aeb3ce (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-404-gaf2eb17bac (Linus Torvalds) Add missing "local_irq_enable()" to C2/C3 exit logic
		    | * | | | | v2.6.15-rc1-403-g1b0997f561 (Linus Torvalds) Revert "[SCSI] fix usb storage oops"
		    | * | | | | v2.6.15-rc1-402-g2741049e66 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/jejb/scsi-rc-fixes-2.6
		    | * | | | | v2.6.15-rc1-401-g2a298a35eb (Nick Piggin) [PATCH] Fix TIF_POLLING_NRFLAG in ACPI idle routines
		    | * | | | | v2.6.15-rc1-400-gdeda498710 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | | v2.6.15-rc1-399-gca98f825ea (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | | v2.6.15-rc1-398-gb67c26e4fc (Linus Torvalds) Merge branch '\''upstream'\'' of git://ftp.linux-mips.org/pub/scm/upstream-linus
		    | * | | | | v2.6.15-rc1-397-gc6b79418a4 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | | | v2.6.15-rc1-396-gf327220b14 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | * | | | | v2.6.15-rc1-395-g31b3c31bca (Michael Krufky) [PATCH] V4l/dvb: Fix typo, removing incorrect info from CONFIG_BT848_DVB kconfig entry.
		    | * | | | | v2.6.15-rc1-394-ga72403594a (Mike Isely) [PATCH] V4l/dvb: Restore missing tuner definition for Hauppauge tuner type 0x103
		    | * | | | | v2.6.15-rc1-393-gab60e303cd (Hans Verkuil) [PATCH] V4L/dvb: fix kernel message (print of %s from random pointer)
		    | * | | | | v2.6.15-rc1-392-g3535396d3a (Mauro Carvalho Chehab) [PATCH] V4L/DVB: SCM update
		    | * | | | | v2.6.15-rc1-391-gf05cb3239d (Carlos Silva) [PATCH] DVB: BUDGET CI card depends on STV0297 demodulator.
		    | * | | | | v2.6.15-rc1-390-g48063a75af (Denis Vlasenko) [PATCH] DVB: Fixes ifs in ves1820 set symbolrate().
		    | * | | | | v2.6.15-rc1-389-g1130ca45c7 (Ralph Metzler) [PATCH] DVB: Fix locking to prevent Oops on SMP systems
		    | * | | | | v2.6.15-rc1-388-g9b9225f0f0 (Steven Toth) [PATCH] DVB: Update Steve'\''s email address.
		    | * | | | | v2.6.15-rc1-387-g15ac8e663b (Adrian Bunk) [PATCH] DVB: Small cleanups and CodeStyle fixes
		    | * | | | | v2.6.15-rc1-386-g18e55eea01 (Tim Schmielau) [PATCH] DVB: Include fixes for 2.6.15-rc1 for removing sched.h from module.h
		    | * | | | | v2.6.15-rc1-385-g363bbf42da (Patrick Boettcher) [PATCH] DVB: Fixed incorrect usage at the private state of the dvb-usb-devices
		    | * | | | | v2.6.15-rc1-384-gded9284684 (Andrew de Quincey) [PATCH] DVB: Fix locking problems and code cleanup
		    | * | | | | v2.6.15-rc1-383-g69459f3d2f (Oliver Endriss) [PATCH] DVB: Fixed DiSEqC timing for saa7146-based budget cards
		    | * | | | | v2.6.15-rc1-382-gf95006f895 (Hans Verkuil) [PATCH] V4L: Add workaround for Hauppauge PVR150 with certain NTSC tuner models
		    | * | | | | v2.6.15-rc1-381-g0fe22865dd (Steven Toth) [PATCH] V4L: Fixed eeprom handling for cx88 and added Nova-T PCI model 90003
		    | * | | | | v2.6.15-rc1-380-gbbf7871e1c (Michael H. Schimek) [PATCH] V4L: Fix bttv ioctls VIDIOC_ENUMINPUT, VIDIOCGTUNER, VIDIOC_QUERYCAP
		    | * | | | | v2.6.15-rc1-379-gfd1eab73d5 (Reimar Doeffinger) [PATCH] V4L: Fix crash when not compiled as module
		    | * | | | | v2.6.15-rc1-378-g1bcd2a3671 (Dwaine Garden) [PATCH] V4L: Write cached value to correct register for SECAM
		    | * | | | | v2.6.15-rc1-377-g13c72805b3 (Michael H. Schimek) [PATCH] V4L: Fixes Bttv raw format to fix VIDIOCSPICT ioctl
		    | * | | | | v2.6.15-rc1-376-g943a49027b (Adrian Bunk) [PATCH] V4L: Makes needlessly global code static
		    | * | | | | v2.6.15-rc1-375-g769e24382d (Mauro Carvalho Chehab) [PATCH] V4L: Some funcions now static and I2C hw code for IR
		    | * | | | | v2.6.15-rc1-374-g6f502b8a78 (Mauro Carvalho Chehab) [PATCH] V4L: Enables audio DMA setting on cx88 chips, even when dma not in use
		    | * | | | | v2.6.15-rc1-373-gc87c948ebd (Michael H. Schimek) [PATCH] V4L: Bttv bytes per line fix
		    | * | | | | v2.6.15-rc1-372-g50ab5edc97 (Nickolay V. Shmyrev) [PATCH] V4L: Fix read() bugs in bttv driver
		    | * | | | | v2.6.15-rc1-371-g3b86b9999d (Mauro Carvalho Chehab) [PATCH] V4L: Removed audio DMA enabling from cx88-core
		    | * | | | | v2.6.15-rc1-370-g53a7338af6 (Ian Pickworth) [PATCH] V4L: Fixes nicam sound
		    | * | | | | v2.6.15-rc1-369-g3ca0ea9806 (Steven Toth) [PATCH] V4L: tveeprom MAC address parsing/cleanup
		    | * | | | | v2.6.15-rc1-368-g759324c3c4 (Steven Toth) [PATCH] V4: Include comments for DVB models and includes missing ones
		    | * | | | | v2.6.15-rc1-367-g97cb445df6 (Luiz Capitulino) [PATCH] V4L: Fixes warning at bttv-driver.c
		    | * | | | | v2.6.15-rc1-366-gf5b974cb16 (Ricardo Cerqueira) [PATCH] V4L: Fix hotplugging issues with saa7134
		    | * | | | | v2.6.15-rc1-365-g938606b02b (Sigmund Augdal Helberg) [PATCH] V4L: Fixes maximum number of VBI devices
		    | * | | | | v2.6.15-rc1-364-gdb1d1d57e9 (David Howells) [PATCH] Keys: Fix permissions check for update vs add
		    | * | | | | v2.6.15-rc1-363-g5c72c34371 (Eugene Surovegin) [PATCH] ppc32: fix treeboot image entrypoint
		    | * | | | | v2.6.15-rc1-362-g42ea0d0378 (Vitaly Bordug) [PATCH] ppc32: Fix incorrect PCI frequency value
		    | * | | | | v2.6.15-rc1-361-g00c1bd54d8 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6
		    | | |_|_|/  
		    | |/| | |   
		    * | | | | v2.6.15-rc1-17-ge538af42e4 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | | 
		    | * | | | v2.6.15-rc1-360-g5666c0947e (Linus Torvalds) Linux v2.6.15-rc4 (tag: v2.6.15-rc4)
		    | * | | | v2.6.15-rc1-359-gd2149b5423 (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-358-g25741b3e43 (Steve French) [CIFS] For previous fix, mode on mkdir needed S_IFDIR left out.
		    | * | | | v2.6.15-rc1-357-g2a138ebb01 (Steve French) [CIFS] Missing parenthesis and typo in previous fix
		    | * | | | v2.6.15-rc1-356-g606c0dafbe (Steve French) Merge with /pub/scm/linux/kernel/git/torvalds/linux-2.6.git
		    | * | | | v2.6.15-rc1-355-g6ab16d2495 (Steve French) [CIFS] Fix umount --force to wake up the pending response queue, not just the request queue. Also periodically wakeup response_q so threads can check if stuck requests have timed out. Workaround Windows server illegal smb length on transact2 findfirst response.
		    | * | | | v2.6.15-rc1-354-g6473a559c3 (Steve French) [CIFS] Fix missing permission check on setattr when noperm mount option is disabled.  Also set mode, uid, gid better on mkdir and create for the case when Unix Extensions is not enabled and setuids is enabled. This is necessary to fix the hole in which chown could be allowed for non-root users in some cases if root mounted, and also to display the mode and uid properly in some cases.
		    | * | | | v2.6.15-rc1-353-g3abb92722a (Steve French) [CIFS] When file is deleted locally but later recreated on the server fix cifs negative dentries so they are freed faster (not requiring umount or readdir e.g.) so the client recognizes the new file on the server more quickly.
		    | * | | | v2.6.15-rc1-352-g458af5439f (Adrian Bunk) [PATCH] drivers/scsi/dpt_i2o.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-351-g2012a116d9 (Adrian Bunk) [PATCH] drivers/infiniband/core/mad.c: fix use-after-release case
		    | * | | | v2.6.15-rc1-350-g16a6317331 (Adrian Bunk) [PATCH] drivers/message/i2o/pci.c: fix a NULL pointer dereference
		    | * | | | v2.6.15-rc1-349-g42aacfba6c (Linus Torvalds) Merge branch '\''drm-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-348-gb3eb67a2ab (Trond Myklebust) SUNRPC: Funny looking code in __rpc_purge_upcall
		    | * | | | v2.6.15-rc1-347-gb37b03b705 (Trond Myklebust) NFS: Fix a spinlock recursion inside nfs_update_inode()
		    | * | | | v2.6.15-rc1-346-gff6040667a (Trond Myklebust) NFSv4: Fix typo in lock caching
		    | * | | | v2.6.15-rc1-345-g36f20c6df7 (Trond Myklebust) NFSv4: Fix buggy nfs_wait_on_sequence()
		    | * | | | v2.6.15-rc1-344-gaf95598744 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | | | v2.6.15-rc1-343-g4ad5bd2568 (Linus Torvalds) Merge git://oss.sgi.com:8090/oss/git/xfs-2.6
		    | * | | | v2.6.15-rc1-342-gcd0cca7bf5 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-341-g6d9885a8ce (Jasper Spaans) [PATCH] fbcon: fix obvious bug in fbcon logo rotation code
		    | * | | | v2.6.15-rc1-340-g33bc227e4e (Linus Torvalds) Merge branch '\''drm-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/airlied/drm-2.6
		    | * | | | v2.6.15-rc1-339-g569cfaadb0 (Nicolas Kaiser) [PATCH] usb serial: remove redundant include
		    | * | | | v2.6.15-rc1-338-g8dd396ec7b (Randy Dunlap) [PATCH] USB: kernel-doc for linux/usb.h
		    | * | | | v2.6.15-rc1-337-g63dc3ff3e0 (David Härdeman) [PATCH] USB: fix USB key generates ioctl_internal_command errors issue
		    | * | | | v2.6.15-rc1-336-g21b1861fb2 (David Brownell) [PATCH] USB: ohci, move ppc asic tweaks nearer pci
		    | * | | | v2.6.15-rc1-335-g188075211c (David Brownell) [PATCH] USB: EHCI updates split init/reinit logic for resume
		    | * | | | v2.6.15-rc1-334-gabcc944806 (David Brownell) [PATCH] USB: EHCI updates mostly whitespace cleanups
		    | * | | | v2.6.15-rc1-333-gf03c17fc9a (David Brownell) [PATCH] USB: EHCI updates
		    | * | | | v2.6.15-rc1-332-gb4723ae3cc (Ian Abbott) [PATCH] USB: ftdi_sio: new IDs for KOBIL devices
		    | * | | | v2.6.15-rc1-331-g0b67ba6360 (Damian Wrobel) [PATCH] USB: SN9C10x driver - bad page state fix
		    | * | | | v2.6.15-rc1-330-gcac1a29346 (Daniel Marjamäki) [PATCH] PCI: direct.c: DBG
		    | * | | | v2.6.15-rc1-329-gf366633fc3 (Randy Dunlap) [PATCH] PCI: kernel-doc fix for pci-acpi.c
		    | * | | | v2.6.15-rc1-328-ged6d14f976 (Rajesh Shah) [PATCH] PCI: remove bogus resource collision error
		    | * | | | v2.6.15-rc1-327-g5a49f2036a (Rajesh Shah) [PATCH] PCI Express Hotplug: clear sticky power-fault bit
		    | * | | | v2.6.15-rc1-326-gdcb890749b (Daniel Marjamäkia) [PATCH] PCI: trivial printk updates in common.c
		    | * | | | v2.6.15-rc1-325-g657a19ebb7 (Eugeniy Meshcheryakov) [PATCH] hwmon: hdaps missing an axis
		    | * | | | v2.6.15-rc1-324-g07eab46db7 (Jean Delvare) [PATCH] hwmon: Fix missing it87 fan div init
		    | * | | | v2.6.15-rc1-323-gd0d3cd6965 (Jean Delvare) [PATCH] hwmon: Fix lm78 VID conversion
		    | * | | | v2.6.15-rc1-322-g2723ab91cb (Yuan Mu) [PATCH] hwmon: Fix missing boundary check when setting W83627THF in0 limits
		    | * | | | v2.6.15-rc1-321-g1adc123079 (Josh Boyer) [PATCH] Add more SCM trees to MAINTAINERS
		    | * | | | v2.6.15-rc1-320-g50306fb539 (Jody McIntyre) [PATCH] Clarify T: field in MAINTAINERS
		    | * | | | v2.6.15-rc1-319-g2c560ace15 (Josh Boyer) [PATCH] MTD git tree location added to MAINTAINERS
		    | * | | | v2.6.15-rc1-318-g2b08c8d046 (Alan Stern) [PATCH] Small fixes to driver core
		    | * | | | v2.6.15-rc1-317-g133747e8d1 (Olaf Rempel) [BRIDGE]: recompute features when adding a new device
		    | * | | | v2.6.15-rc1-316-gde919820cf (Benoit Boissinot) [NETFILTER]: ip_conntrack_netlink.c needs linux/interrupt.h
		    | * | | | v2.6.15-rc1-315-g479ef592f3 (Oleg Drokin) [PATCH] 32bit integer overflow in invalidate_inode_pages2()
		    | * | | | v2.6.15-rc1-314-g02b7068221 (Andrew Morton) [PATCH] jffs2 debug gcc-2.9x fix
		    | * | | | v2.6.15-rc1-313-g5e391dc9e3 (David Gibson) [PATCH] powerpc: fix for hugepage areas straddling 4GB boundary
		    | * | | | v2.6.15-rc1-312-ge9b15b54d3 (Benjamin Herrenschmidt) [PATCH] Fix crash in unregister_console()
		    | * | | | v2.6.15-rc1-311-g962b564cf1 (Oleg Nesterov) [PATCH] fix do_wait() vs exec() race
		    | * | | | v2.6.15-rc1-310-g8bf1101bd5 (Jim Keniston) [PATCH] kprobes: Fix return probes on sys_execve
		    | * | | | v2.6.15-rc1-309-g7c72aaf296 (Hugh Dickins) [PATCH] mm: fill arch atomic64 gaps
		    | * | | | v2.6.15-rc1-308-g7ce774b480 (Hugh Dickins) [PATCH] mm: powerpc init_mm without ptlock
		    | * | | | v2.6.15-rc1-307-g01edcd891c (Hugh Dickins) [PATCH] mm: powerpc ptlock comments
		    | * | | | v2.6.15-rc1-306-gcc3327e7df (Hugh Dickins) [PATCH] mm: unbloat get_futex_key
		    | * | | | v2.6.15-rc1-305-g7b6ac9dffe (Hugh Dickins) [PATCH] mm: update split ptlock Kconfig
		    | * | | | v2.6.15-rc1-304-gc101e77301 (Andrew Morton) [PATCH] revert floppy-fix-read-only-handling
		    | * | | | v2.6.15-rc1-303-gc2b5a251b9 (Matthew Wilcox) [PATCH] Check the irq number is within bounds
		    | * | | | v2.6.15-rc1-302-g2d0ebb3603 (Linus Torvalds) Revert "[NET]: Shut up warnings in net/core/flow.c"
		    | * | | | v2.6.15-rc1-301-g1778d55edb (Linus Torvalds) compat-ioctl.c: fix compile with no CONFIG_JBD
		    | * | | | v2.6.15-rc1-300-gac3461ad63 (Linus Torvalds) Fix up GFP_ZONEMASK for GFP_DMA32 usage
		    | * | | | v2.6.15-rc1-299-g4b4a27dff4 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * | | | v2.6.15-rc1-298-ge6d184e331 (Neil Horman) [NET]: Fix ifenslave to not fail on lack of IP information
		    | * | | | v2.6.15-rc1-297-g00cb277a4a (Pablo Neira Ayuso) [NETFILTER] ctnetlink: Fix refcount leak ip_conntrack/nat_proto
		    | * | | | v2.6.15-rc1-296-g0ff60a4567 (Jamal Hadi Salim) [IPV4]: Fix secondary IP addresses after promotion
		    | * | | | v2.6.15-rc1-295-gc27bd492fd (Herbert Xu) [NETLINK]: Use tgid instead of pid for nlmsg_pid
		    | * | | | v2.6.15-rc1-294-gaf2b4079ab (Russell King) [NET]: Shut up warnings in net/core/flow.c
		    | * | | | v2.6.15-rc1-293-gb3a5225f31 (Roman Zippel) [PATCH] prefer pkg-config for the QT check
		    | * | | | v2.6.15-rc1-292-g7692c5dd48 (Jonathan E Brassow) [PATCH] device-mapper raid1: drop mark_region spinlock fix
		    | * | | | v2.6.15-rc1-291-g233886dd32 (jblunck@suse.de) [PATCH] device-mapper snapshot: bio_list fix
		    | * | | | v2.6.15-rc1-290-g640eb3b045 (Stefan Bader) [PATCH] device-mapper dm-mpath: endio spinlock fix
		    | * | | | v2.6.15-rc1-289-g0e56822d30 (Alasdair G Kergon) [PATCH] device-mapper: mirror log bitset fix
		    | * | | | v2.6.15-rc1-288-gc4cc66351a (Alasdair G Kergon) [PATCH] device-mapper: list_versions fix
		    | * | | | v2.6.15-rc1-287-gb6fcc80d03 (Kiyoshi Ueda) [PATCH] device-mapper dm-ioctl: missing put in table load error case
		    | * | | | v2.6.15-rc1-286-g98766fbe60 (Randy Dunlap) [PATCH] kernel Doc/ URL corrections
		    | * | | | v2.6.15-rc1-285-g6c52f1377d (Dave Jones) [PATCH] dell_rbu driver depends on x86[64]
		    | * | | | v2.6.15-rc1-284-g79e448bf2d (Matthew Dobson) [PATCH] Fix a bug in scsi_get_command
		    | * | | | v2.6.15-rc1-283-ge738cf6d03 (Grant Coady) [PATCH] cpufreq: silence cpufreq for UP
		    | * | | | v2.6.15-rc1-282-g0bd0f9fb19 (Eric Paris) [PATCH] hugetlb: fix race in set_max_huge_pages for multiple updaters of nr_huge_pages
		    | * | | | v2.6.15-rc1-281-g5ef897c71a (Antonino A. Daplas) [PATCH] vgacon: Fix usage of stale height value on vc initialization
		    | * | | | v2.6.15-rc1-280-gb4627dea03 (Antonino A. Daplas) [PATCH] fbcon: Console Rotation - Fix wrong shift calculation
		    | * | | | v2.6.15-rc1-279-g74a8a65c52 (David Gibson) [PATCH] Fix hugetlbfs_statfs() reporting of block limits
		    | * | | | v2.6.15-rc1-278-g86e07ce71a (David Gibson) [PATCH] Fix error handling with put_compat_statfs()
		    | * | | | v2.6.15-rc1-277-gf3d48f0373 (Hugh Dickins) [PATCH] unpaged: fix sound Bad page states
		    | * | | | v2.6.15-rc1-276-g0b0db14c53 (Hugh Dickins) [PATCH] unpaged: copy_page_range vma
		    | * | | | v2.6.15-rc1-275-g689bcebfda (Hugh Dickins) [PATCH] unpaged: PG_reserved bad_page
		    | * | | | v2.6.15-rc1-274-gf57e88a8d8 (Hugh Dickins) [PATCH] unpaged: ZERO_PAGE in VM_UNPAGED
		    | * | | | v2.6.15-rc1-273-gee498ed730 (Hugh Dickins) [PATCH] unpaged: anon in VM_UNPAGED
		    | * | | | v2.6.15-rc1-272-g920fc356f5 (Hugh Dickins) [PATCH] unpaged: COW on VM_UNPAGED
		    | * | | | v2.6.15-rc1-271-g101d2be764 (Hugh Dickins) [PATCH] unpaged: VM_NONLINEAR VM_RESERVED
		    | * | | | v2.6.15-rc1-270-g0b14c179a4 (Hugh Dickins) [PATCH] unpaged: VM_UNPAGED
		    | * | | | v2.6.15-rc1-269-g664beed019 (Hugh Dickins) [PATCH] unpaged: unifdefed PageCompound
		    | * | | | v2.6.15-rc1-268-g1cdca61bf8 (Hugh Dickins) [PATCH] unpaged: sound nopage get_page
		    | * | | | v2.6.15-rc1-267-g83e9b7e929 (Hugh Dickins) [PATCH] unpaged: private write VM_RESERVED
		    | * | | | v2.6.15-rc1-266-ged5297a940 (Hugh Dickins) [PATCH] unpaged: get_user_pages VM_RESERVED
		    | * | | | v2.6.15-rc1-265-gaa1a64ee12 (Jeff Dike) [PATCH] uml: eliminate use of libc PAGE_SIZE
		    | * | | | v2.6.15-rc1-264-g17d469715c (Jeff Dike) [PATCH] uml: properly invoke x86_64 system calls
		    | * | | | v2.6.15-rc1-263-ge23181deec (Jeff Dike) [PATCH] uml: eliminate anonymous union and clean up symlink lossage
		    | * | | | v2.6.15-rc1-262-g39d730ab87 (Jeff Dike) [PATCH] uml: eliminate use of local in clone stub
		    | * | | | v2.6.15-rc1-261-g18317ab0ca (Richard Knutsson) [PATCH] net: Fix compiler-error on dgrs.c when !CONFIG_PCI
		    | * | | | v2.6.15-rc1-260-g989e4d6cbc (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/scjody/ieee1394
		    | * | | | v2.6.15-rc1-259-g5ea8051a23 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | | v2.6.15-rc1-258-g66b5920f61 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | | v2.6.15-rc1-257-g49bd96c2ca (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | * | | | v2.6.15-rc1-256-g8ad9ebb391 (Jens Axboe) [PATCH] as-iosched: remove state assertion in as_add_request()
		    | * | | | v2.6.15-rc1-255-gf9e6bfa141 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davej/agpgart
		    | * | | | v2.6.15-rc1-254-g1a324727ca (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | | | v2.6.15-rc1-253-gdb93a82fa9 (Dmitry Torokhov) [PATCH] Fix an OOPS is CinergyT2
		    | * | | | v2.6.15-rc1-252-g9e18fcdd34 (Andi Kleen) [PATCH] Remove compat ioctl semaphore
		    | * | | | v2.6.15-rc1-251-ge6c667592e (Jacob.Shin@amd.com) [PATCH] Fix x86_64/msr.h interface to agree with i386/msr.h
		    | * | | | v2.6.15-rc1-250-gfbe83e209a (Ashok Raj) [PATCH] Register disabled CPUs
		    | * | | | v2.6.15-rc1-249-gd7169160bb (Andi Kleen) [PATCH] i386: Use bigsmp for > 8 core Opteron systems
		    | * | | | v2.6.15-rc1-248-g252ec9e28f (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/sfrench/cifs-2.6
		    | * | | | v2.6.15-rc1-247-gd4892279d7 (Dmitry Torokhov) Fix missing initialization in ir-kbd-gpio.c
		    | * | | | v2.6.15-rc1-246-gd271d1c221 (Dmitry Torokhov) Fix an OOPS when initializing IR remote on saa7134
		    | * | | | v2.6.15-rc1-245-g9e50afd0cb (Dmitry Torokhov) Input: make serio and gameport more swsusp friendly
		    | * | | | v2.6.15-rc1-244-gbd0ef2356c (Dmitry Torokhov) Input: handle failures in input_register_device()
		    | * | | | v2.6.15-rc1-243-ge597f0c80d (Dmitry Torokhov) Input: uinput - don'\''t use "interruptible" in FF code
		    | * | | | v2.6.15-rc1-242-g59c7c0377e (Dmitry Torokhov) Input: uinput - add UI_SET_SWBIT ioctl
		    | * | | | v2.6.15-rc1-241-g29506415a0 (Dmitry Torokhov) Input: uinput - convert to dynalloc allocation
		    | * | | | v2.6.15-rc1-240-ge753b650e1 (Miloslav Trmac) Input: wistron - disable wifi/bluetooth on suspend
		    | * | | | v2.6.15-rc1-239-ga5b0cc80bc (Dmitry Torokhov) Input: wistron - add PM support
		    | * | | | v2.6.15-rc1-238-g22a397e2c1 (Dmitry Torokhov) Input: wistron - convert to dynamic input_dev allocation
		    | * | | | v2.6.15-rc1-237-g84b256a663 (Bernhard Rosenkraenzer) Input: wistron - add support for Acer Aspire 1500 notebooks
		    | * | | | v2.6.15-rc1-236-ge9fb028ea2 (Andrew Morton) Input: wistron - disable for x86_64
		    | * | | | v2.6.15-rc1-235-g5fc1468029 (Dmitry Torokhov) Input: add Wistron driver
		    | * | | | v2.6.15-rc1-234-g0d4c859734 (Dmitry Torokhov) Input: atkbd - speed up setting leds/repeat state
		    | | |_|/  
		    | |/| |   
		    * | | | v2.6.15-rc1-14-g4af452bd03 (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-233-g3bedff1d73 (Linus Torvalds) Linux v2.6.15-rc2 (tag: v2.6.15-rc2)
		    | * | | v2.6.15-rc1-232-g44779149e9 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-231-g8ee3f40267 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * | | v2.6.15-rc1-230-g3b762d321a (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-drvmodel
		    | * | | v2.6.15-rc1-229-g29ac878a71 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | | v2.6.15-rc1-228-g54c4e6b5fe (Paul Mackerras) powerpc: Fix bug in timebase synchronization on 32-bit SMP powermac
		    | * | | v2.6.15-rc1-227-g0212ddd839 (Paul Mackerras) powerpc: Merge spinlock.h
		    | * | | v2.6.15-rc1-226-g21a6290220 (Paul Mackerras) powerpc: move include/asm-ppc64/ptrace-common.h to arch/powerpc/kernel
		    | * | | v2.6.15-rc1-225-gf8ef270596 (Paul Mackerras) powerpc: Merge pci.h
		    | * | | v2.6.15-rc1-224-g047ea78465 (Paul Mackerras) powerpc: Trivially merge several headers from asm-ppc64 to asm-powerpc
		    | * | | v2.6.15-rc1-223-g800fc3eeb0 (David Gibson) [PATCH] powerpc: Remove imalloc.h
		    | * | | v2.6.15-rc1-222-g0e6850f615 (Paul Mackerras) Merge branch '\''mymerge'\'' of ssh://ozlabs.org/home/sfr/kernel-sfr
		    | * | | v2.6.15-rc1-221-ge53566409c (Benjamin Herrenschmidt) [PATCH] powerpc: Fix setting MPIC priority
		    * | | | v2.6.15-rc1-13-g625876f32e (Jeff Garzik) Merge branch '\''master'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-220-gb286e39207 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/bart/ide-2.6
		    | * | | v2.6.15-rc1-219-gbcb6ad1f5a (David S. Miller) [COMPAT]: EXT3_IOC_SETVERSION is _IOW() not _IOR().
		    | * | | v2.6.15-rc1-218-g9b152d53b7 (Linus Torvalds) Merge branch '\''for-linus'\'' of master.kernel.org:/pub/scm/linux/kernel/git/roland/infiniband
		    | * | | v2.6.15-rc1-217-g62ae144f56 (Linus Torvalds) Merge branch '\''parisc'\'' of master.kernel.org:/pub/scm/linux/kernel/git/kyle/parisc-2.6
		    | * | | v2.6.15-rc1-216-gbcd039b230 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://brick.kernel.dk/data/git/linux-2.6-block
		    | * | |   v2.6.15-rc1-215-ge67b23c71c (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/netdev-2.6
		    | |\ \ \  
		    | * | | | v2.6.15-rc1-214-gd4bf205305 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * | | | v2.6.15-rc1-213-g8907e94be2 (Greg Kroah-Hartman) [PATCH] update Documentation/00-INDEX
		    | * | | | v2.6.15-rc1-212-gd36cc9d081 (Greg Kroah-Hartman) [PATCH] Add HOWTO do kernel development document to the Documentation directory
		    | * | | | v2.6.15-rc1-211-g6fb0425b99 (Jody McIntyre) [PATCH] Add SCM info to MAINTAINERS
		    | * | | | v2.6.15-rc1-210-gcdf2c465f0 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/aegl/linux-2.6
		    | | |/ /  
		    | |/| |   
		    * | | |   v2.6.15-rc1-12-gc902f981b7 (Jeff Garzik) Merge branch '\''upstream-fixes'\'' (Draft #1 Merge)
		    |\ \ \ \  
		    | | |/ /  
		    | |/| |   
		    | * | | v2.6.15-rc1-223-gf7492f17f2 (Jeff Garzik) [wireless hermes] build fix
		    | * | | v2.6.15-rc1-222-g51c83a946d (Jeff Garzik) Merge branch '\''upstream-fixes'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    * | | | v2.6.15-rc1-11-g97bae8dc96 (Jeff Garzik) Merge branch '\''upstream-fixes'\''
		    |\| | | 
		    | * | | v2.6.15-rc1-221-gcea00da397 (Andrew Morton) [PATCH] git-netdev-all-ieee80211_get_payload-warning-fix
		    | * | | v2.6.15-rc1-220-gc5b42f343d (Gabriel A. Devenyi) [PATCH] drivers/net/wireless/hermes.c unsigned int comparision
		    | * | | v2.6.15-rc1-219-gcbf7c42b72 (Roger While) [PATCH] prism54 : Remove extraneous udelay/register read
		    | * | | v2.6.15-rc1-218-g3445470932 (Ralf Baechle) [PATCH] SAA9730: Add missing header bits.
		    | * | | v2.6.15-rc1-217-g0c0abbc580 (Ralf Baechle) [PATCH] au1000_eth: Include <linux/config.h>
		    | * | | v2.6.15-rc1-216-g70f1e002cf (Ralf Baechle) [PATCH] IOC3: Replace obsolete PCI API
		    | * | | v2.6.15-rc1-215-g620d9aa95b (John W. Linville) [PATCH] i82593.h: make header comment GPL-compatible
		    | * | | v2.6.15-rc1-214-g2afecc047e (Jesse Brandeburg) [PATCH] e100: re-enable microcode with more useful defaults
		    | * | | v2.6.15-rc1-213-gf1b8c63ef4 (Jeff Garzik) Merge branch '\''halasa-hdlc'\'' of git://git.tuxdriver.com/git/netdev-jwl
		    | * | | v2.6.15-rc1-212-g9724212646 (Jeff Garzik) Merge branch '\''for-jeff'\'' of git://electric-eye.fr.zoreil.com/home/romieu/linux-2.6
		    | * | | v2.6.15-rc1-211-ge52542443a (Russell King) [PATCH] smc91x: fix bank mismatch
		    | * | | v2.6.15-rc1-210-g5d0571d915 (Nicolas Pitre) [PATCH] smc91x: fix one source of spurious interrupts
		    | |/ /  
		    * | | v2.6.15-rc1-6-g638cbac8de (Jeff Garzik) Merge branch '\''master'\'' (Incremental Merge #2)
		    |\| | 
		    | * | v2.6.15-rc1-209-gfc71fe40d2 (Martin Schwidefsky) [PATCH] s390: fix class_device_create calls in 3270 the driver (Merge Base, Alt Merge Base #2, Draft #2 Origin, Draft #1 Origin)
		    | * | v2.6.15-rc1-208-gb50ce2324c (Andy Whitcroft) [PATCH] ppc64 need HPAGE_SHIFT when huge pages disabled
		    | * | v2.6.15-rc1-207-gc0e485216d (NeilBrown) [PATCH] md: fix is_mddev_idle calculation now that disk/sector accounting happens when request completes
		    | * | v2.6.15-rc1-206-g34ef75f09f (Neil Brown) [PATCH] md: don'\''t pass a NULL file* into ->prepare_write()
		    | * | v2.6.15-rc1-205-gc4b32b8b01 (Kylene Jo Hall) [PATCH] tpm: remove PCI kconfig dependency
		    | * | v2.6.15-rc1-204-g90612b308f (Kylene Jo Hall) [PATCH] tpm: use ioread8 and iowrite8
		    | * | v2.6.15-rc1-203-gba3961152e (Kylene Jo Hall) [PATCH] tpm: use flush_scheduled_work()
		    | * | v2.6.15-rc1-202-g966cc04b4d (Vitaly Bordug) [PATCH] ppc32: add missing define for fs_enet Ethernet driver
		    | * | v2.6.15-rc1-201-g44f080c46e (Matt Domsch) [PATCH] ipmi: missing NULL test for kthread
		    | * | v2.6.15-rc1-200-g58bb01a9cd (Hans Reiser) [PATCH] re-export clear_page_dirty_for_io()
		    | * | v2.6.15-rc1-199-g996417d2c4 (Paul E. McKenney) [PATCH] add success/failure indication to RCU torture test
		    | * | v2.6.15-rc1-198-g2463ade2cb (Andrey Volkov) [PATCH] Fix copy-paste bug in ohci-ppc-soc.c
		    | * | v2.6.15-rc1-197-g2203d6ed44 (Linus Torvalds) Fix ACPI processor power block initialization
		    | * | v2.6.15-rc1-196-g2656c076e3 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | v2.6.15-rc1-195-g811803c557 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * | v2.6.15-rc1-194-g42f9cabebe (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | v2.6.15-rc1-193-g976164497d (Kumar Gala) [PATCH] ppc: Fix warnings related to seq_file
		    | * | v2.6.15-rc1-192-g6b1de9161e (Jens Axboe) [PATCH] VM: fix zone list restart in page allocatate
		    | * | v2.6.15-rc1-191-gbb83398667 (Greg Kroah-Hartman) [PATCH] USB: add the anydata usb-serial driver
		    | * | v2.6.15-rc1-190-g2d117403ae (Greg Kroah-Hartman) [PATCH] USB: delete the nokia_dku2 driver
		    | * | v2.6.15-rc1-189-g654f31189e (Greg Kroah-Hartman) [PATCH] USB: move CONFIG_USB_DEBUG checks into the Makefile
		    | * | v2.6.15-rc1-188-g87cf203935 (Richard Purdie) [PATCH] USB: OHCI lh7a404 platform device conversion fixup
		    | * | v2.6.15-rc1-187-g9465663965 (Antti Andreimann) [PATCH] USB: Maxtor OneTouch button support for older drives
		    | * | v2.6.15-rc1-186-g058120d70e (Andrew Morton) [PATCH] usb devio warning fix
		    | * | v2.6.15-rc1-185-gd23b536bb7 (Herbert Xu) [PATCH] USB: fix race in kaweth disconnect
		    | * | v2.6.15-rc1-184-g8845add380 (Daniel Drake) [PATCH] usb-storage: Fix detection of kodak flash readers in shuttle_usbat driver
		    | * | v2.6.15-rc1-183-g9142d59a45 (Oliver Neukum) [PATCH] USB: Adapt microtek driver to new scsi features
		    | * | v2.6.15-rc1-182-gb8f4c1d667 (Luiz Fernando Capitulino) [PATCH] USB: pl2303: updates pl2303_update_line_status()
		    | * | v2.6.15-rc1-181-ga8310f3b8b (Luiz Fernando Capitulino) [PATCH] USB: pl2303: adds new IDs.
		    | * | v2.6.15-rc1-180-gc9d00fc148 (David Brownell) [PATCH] USB: onetouch doesn'\''t suspend yet
		    | * | v2.6.15-rc1-179-gb0ce84d553 (Josef Balatka) [PATCH] USB: cp2101.c: Jablotron usb serial interface identification
		    | * | v2.6.15-rc1-178-gc5dbf868e2 (Pavel Machek) [PATCH] USB: kill unneccessary usb-storage blacklist entries
		    | * | v2.6.15-rc1-177-g777da5905e (Andrew Morton) [PATCH] USB: usbdevfs_ioctl 32bit fix
		    | * | v2.6.15-rc1-176-gbc7cb323ba (OGAWA Hirofumi) [PATCH] usbfs: usbfs_dir_inode_operations cleanup
		    | * | v2.6.15-rc1-175-gc611d2cd2f (Marcel Holtmann) [PATCH] USB: Delete leftovers from bluetty driver
		    | * | v2.6.15-rc1-174-gd4ece29d89 (Dmitry Torokhov) [PATCH] USB: fix '\''unused variable'\'' warning
		    | * | v2.6.15-rc1-173-gebb6f371ac (Ping Cheng) [PATCH] USB: wacom tablet driver update
		    | * | v2.6.15-rc1-172-g116d75bd4d (Ping Cheng) [PATCH] USB: add new wacom devices to usb hid-core list
		    | * | v2.6.15-rc1-171-g80ed89f610 (Greg Kroah-Hartman) [PATCH] USB Serial: rename ChangeLog.old
		    | * | v2.6.15-rc1-170-gcca2362c64 (Greg Kroah-Hartman) [PATCH] USB: fix build breakage in dummy_hcd.c
		    | * | v2.6.15-rc1-169-g1a7ec1a6a1 (Deepak Saxena) [PATCH] Fix IXP4xx I2C driver build breakage
		    | * | v2.6.15-rc1-168-g7652aab77f (Linus Torvalds) Merge branch '\''upstream'\'' of git://ftp.linux-mips.org/pub/scm/upstream-linus
		    | * | v2.6.15-rc1-167-gcd02e27b15 (Linus Torvalds) x86: Fix silly typo in recent <asm/signal.h> fixes
		    | * | v2.6.15-rc1-166-g6027994423 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | v2.6.15-rc1-165-gd0fa7e9f8e (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | v2.6.15-rc1-164-gfbf0e1348e (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * | v2.6.15-rc1-163-gb7fd1edd2c (Constantine Gavrilov) [PATCH] x86: fix sigaddset() inline asm memory constraint
		    | * | v2.6.15-rc1-162-g3b26b1100e (Zhu Yi) [PATCH] ipw2200: fix error log offset calculation
		    | * | v2.6.15-rc1-161-gefb3442cf1 (Pekka Enberg) [PATCH] ipw2200: disallow direct scanning when device is down
		    | * | v2.6.15-rc1-160-g0db169f970 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * | v2.6.15-rc1-159-gd58a75ef75 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * | v2.6.15-rc1-158-gf6ff56cd56 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/net-2.6
		    | * | v2.6.15-rc1-157-gfb6d73d301 (Paul Mackerras) [PATCH] powerpc: Fix sparsemem with memory holes [was Re: ppc64 oops..]
		    | * | v2.6.15-rc1-156-g1e185b97b4 (Chen, Kenneth W) [PATCH] ia64: cpu_idle performance bug fix
		    | * | v2.6.15-rc1-155-g47227d50c4 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * | v2.6.15-rc1-154-g7ae8c5ec12 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * | v2.6.15-rc1-153-ge1f1def6ef (Dave Jones) [PATCH] oops-tracing: mention extended VGA
		    | * | v2.6.15-rc1-152-g1d193f4f11 (Ben Collins) [PATCH] Update location of ll_rw_blk.c in docs
		    | * | v2.6.15-rc1-151-g400bb2369d (Grant Coady) [PATCH] cciss_scsi warning fix
		    | * | v2.6.15-rc1-150-g0c53508980 (Christoph Hellwig) [PATCH] v850: use generic hardirq code
		    | * | v2.6.15-rc1-149-gf4eeb0a20f (Miles Bader) [PATCH] v850: Add missing include in hardirq.h
		    | * | v2.6.15-rc1-148-g228322f13f (Miles Bader) [PATCH] v850: Fix show_interrupts
		    | * | v2.6.15-rc1-147-g09071e35f9 (Toni Mueller) [PATCH] sdladrv.c build fix
		    | * | v2.6.15-rc1-146-gd6a1a64aec (Andrew Morton) [PATCH] hfc_usb: fix usb device table
		    | * | v2.6.15-rc1-145-g93588e2284 (NeilBrown) [PATCH] md: make md threads interruptible again
		    | * | v2.6.15-rc1-144-ge8a0033451 (NeilBrown) [PATCH] md: mark START_ARRAY deprecated with a date
		    | * | v2.6.15-rc1-143-g1887b93529 (NeilBrown) [PATCH] knfsd: make sure nfsd doesn'\''t hog a cpu forever
		    | * | v2.6.15-rc1-142-gfa63b22982 (Ben Collins) [PATCH] Add missing EXPORT_SYMBOLS() for __ide_mm_* functions on powerpc
		    | * | v2.6.15-rc1-141-g3225e1d3d1 (Corey Minyard) [PATCH] ipmi: bump-driver-version
		    | * | v2.6.15-rc1-140-gd4ed803c56 (Harald Welte) [PATCH] Make sysctl.h (again) usable from userspace
		    | * | v2.6.15-rc1-139-g19842d6734 (Vivek Goyal) [PATCH] drop "[PATCH] i386 kexec-on-panic: Don'\''t shutdown the apics"
		    * | | v2.6.15-rc1-5-gf055408957 (Jeff Garzik) Merge branch '\''master'\'' (Initial Merge)
		    |\| | 
		    | |/  
		    |/|   
		    | * v2.6.15-rc1-138-g4060994c3e (Linus Torvalds) Merge x86-64 update from Andi (Alt Merge Base #1)
		    | * v2.6.15-rc1-137-g0174f72f84 (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/paulus/powerpc-merge
		    | * v2.6.15-rc1-136-g302fe1758d (Yasuyuki Kozakai) [NETFILTER] fix leak of fragment queue at unloading nf_conntrack_ipv6
		    | * v2.6.15-rc1-135-g1ba430bc3e (Yasuyuki Kozakai) [NETFILTER] nf_conntrack: fix possibility of infinite loop while evicting nf_ct_frag6_queue
		    | * v2.6.15-rc1-134-g7686a02c0e (Yasuyuki Kozakai) [NETFILTER]: fix type of sysctl variables in nf_conntrack_ipv6
		    | * v2.6.15-rc1-133-g9bdf87d90b (Yasuyuki Kozakai) [NETFILTER]: cleanup IPv6 Netfilter Kconfig
		    | * v2.6.15-rc1-132-g47d4305bf2 (Krzysztof Oledzki) [NETFILTER]: link '\''netfilter'\'' before ipv4
		    | * v2.6.15-rc1-131-g37d2e7a20d (Harald Welte) [NETFILTER] nfnetlink: unconditionally require CAP_NET_ADMIN
		    | * v2.6.15-rc1-130-g3746a2b140 (KOVACS Krisztian) [NETFILTER] nf_conntrack: Add missing code to TCP conntrack module
		    | * v2.6.15-rc1-129-g5655820852 (Pablo Neira Ayuso) [NETFILTER] ctnetlink: More thorough size checking of attributes
		    | * v2.6.15-rc1-128-gc0400c4f5a (Pablo Neira Ayuso) [NETFILTER] nfnetlink: skip size check if size not specified (== 0)
		    | * v2.6.15-rc1-127-gdbd36ea496 (Pablo Neira Ayuso) [NETFILTER] ctnetlink: use size_t to make gcc-4.x happy
		    | * v2.6.15-rc1-126-gee90f62b3e (Linus Torvalds) Merge git://git.kernel.org/pub/scm/linux/kernel/git/brodo/pcmcia-fixes-2.6
		    | * v2.6.15-rc1-125-g70ac551651 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-arm
		    | * v2.6.15-rc1-124-g7f729ccff3 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-serial
		    | * v2.6.15-rc1-123-gcbc7495182 (Linus Torvalds) Merge master.kernel.org:/home/rmk/linux-2.6-mmc
		    | * v2.6.15-rc1-122-g71f95cfbcf (Martin Waitz) [PATCH] DocBook: revert xmlto use for .ps and .pdf documentation
		    | * v2.6.15-rc1-121-ge56367fe70 (Martin Waitz) [PATCH] DocBook: comment about paper type
		    | * v2.6.15-rc1-120-gddad86c2d6 (Martin Waitz) [PATCH] DocBook: include printk documentation
		    | * v2.6.15-rc1-119-gaeec46b97a (Martin Waitz) [PATCH] DocBook: allow to mark structure members private
		    | * v2.6.15-rc1-118-gf5f4917c92 (Jan Beulich) [PATCH] make vesafb build without CONFIG_MTRR
		    | * v2.6.15-rc1-117-g60f6c464d1 (Hans Verkuil) [PATCH] v4l: 976: ensure consistent v4l firmware prefixes
		    | * v2.6.15-rc1-116-gc3e6300243 (Mauro Carvalho Chehab) [PATCH] v4l: 977: fix broken dependency needed for sa7134 module
		    | * v2.6.15-rc1-115-gd5ee43afc9 (Ricardo Cerqueira) [PATCH] v4l: 975: apply saa7134-alsa fixes
		    | * v2.6.15-rc1-114-gc01ee851d3 (Michael Krufky) [PATCH] v4l: 974: saa7134 shouldn'\''t DEPEND on SND_PCM_OSS. Instead, SELECT it.
		    | * v2.6.15-rc1-113-g93067f387e (Dave Jones) [PATCH] v4l: saa711x driver doesn'\''t need segment.h
		    | * v2.6.15-rc1-112-g24b59258eb (Mike Krufky) [PATCH] v4l: prevent saa7134 alsa undefined warnings
		    | * v2.6.15-rc1-111-ge77f34d694 (Mauro Carvalho Chehab) [PATCH] v4l: (966.1) Removes Obsoleted i2c-compat.h from newer drivers
		    | * v2.6.15-rc1-110-g1f4b33651c (Hans Verkuil) [PATCH] v4l: (966) Authorship fixes for new Modules
		    | * v2.6.15-rc1-109-ge19b2fcccd (Hans Verkuil) [PATCH] v4l: (948) adds support for saa7115 video decoder
		    | * v2.6.15-rc1-108-g9e1e28da40 (Michael Krufky) [PATCH] v4l: (963.1) hybrid v4l/dvb: remove duplicated code
		    | * v2.6.15-rc1-107-g6555f4322f (Mauro Carvalho Chehab) [PATCH] v4l: (963) em28xx IR fixup
		    | * v2.6.15-rc1-106-g80d2ad9259 (Ricardo Cerqueira) [PATCH] v4l: (962) Added new saa7134 card (MSI TV@anywhere plus)
		    | * v2.6.15-rc1-105-g3717e170e1 (Tyler Trafford) [PATCH] v4l: (958) Make cx25840 use firmware image named '\''cx25840.fw'\''
		    | * v2.6.15-rc1-104-g4aabf6331f (Ricardo Cerqueira) [PATCH] v4l: (951) Make saa7134-oss as a stand-alone module
		    | * v2.6.15-rc1-103-g714a095abf (Mauro Carvalho Chehab) [PATCH] v4l: (950) Added compiler options for cx25840 saa7115 and saa7127
		    | * v2.6.15-rc1-102-g70146cfc84 (Hartmut Hackmann) [PATCH] v4l: (949) Added support for secam l'\''
		    | * v2.6.15-rc1-101-gbd985160a9 (Hans Verkuil) [PATCH] v4l: (946) adds support for cx25840 video decoder
		    | * v2.6.15-rc1-100-gb2f0648ffd (Hans Verkuil) [PATCH] v4l: (945) adds a new include for internal v4l2 ioctls and api
		    | * v2.6.15-rc1-99-g419d4e753a (Andrew Morton) [PATCH] v4l-944-added-driver-for-saa7127-video-tidy
		    | * v2.6.15-rc1-98-gcfbb5b8cb0 (Hans Verkuil) [PATCH] v4l: (944) added driver for saa7127 video decoder
		    | * v2.6.15-rc1-97-g6c6c0b2c27 (Mark Weaver) [PATCH] v4l: (939) Support for nebula rc5 based gpio remote
		    | * v2.6.15-rc1-96-g871242b93e (Nickolay V. Shmyrev) [PATCH] v4l: (937) Included missing interrupt.h at saa7134-alsa.c
		    | * v2.6.15-rc1-95-g633323ffff (Bill Pechter) [PATCH] v4l:: (936) Support for sabrent bt848 version
		    | * v2.6.15-rc1-94-g8069695c9e (Ricardo Cerqueira) [PATCH] v4l: (935) Moved common IR stuff to ir-common.c
		    | * v2.6.15-rc1-93-g800d3c6f90 (Mauro Carvalho Chehab) [PATCH] v4l: (943) added secam l video standard
		    | * v2.6.15-rc1-92-gc817e76342 (Ricardo Cerqueira) [PATCH] v4l: (930) Alsa fixes and improvements
		    | * v2.6.15-rc1-91-g770599d075 (Mauro Carvalho Chehab) [PATCH] v4l: (926.1) Added compiling options for wm8775 and cs53l32a chips
		    | * v2.6.15-rc1-90-g6ad44229ec (Jesper Juhl) [PATCH] README: add info about -stable to README and point at applying-patches.txt
		    | * v2.6.15-rc1-89-g3f39894d1b (George Anzinger) [PATCH] timespec: normalize off by one errors
		    | * v2.6.15-rc1-88-g09e12f9f6b (Kylene Jo Hall) [PATCH] tpm: locking fix
		    | * v2.6.15-rc1-87-gf6a2382cec (Kylene Jo Hall) [PATCH] tpm: dev_mask handling fix
		    | * v2.6.15-rc1-86-gad5ea3cc5f (Kylene Jo Hall) [PATCH] tpm: updates for new hardware
		    | * v2.6.15-rc1-85-gc0131c1432 (Kylene Jo Hall) [PATCH] tpm: necessary PPC64 function exports
		    | * v2.6.15-rc1-84-g36174494b6 (Diego Calleja) [PATCH] oops-tracing: mention digital photos
		    | * v2.6.15-rc1-83-g113fab1386 (matthieu castet) [PATCH] fix leaks in request_firmware_nowait
		    | * v2.6.15-rc1-82-gff6ed4063d (Andrew Morton) [PATCH] acct.h needs jiffies.h
		    | * v2.6.15-rc1-81-gec63f22dc3 (Johann Lombardi) [PATCH] ext2: remove duplicate newlines in ext2_fill_super
		    | * v2.6.15-rc1-80-g5ef1c49f8f (Zach Brown) [PATCH] aio: don'\''t ref kioctx after decref in put_ioctx
		    | * v2.6.15-rc1-79-gd00689af6b (Zach Brown) [PATCH] aio: replace locking comments with assert_spin_locked()
		    | * v2.6.15-rc1-78-g20dcae3243 (Zach Brown) [PATCH] aio: remove kioctx from mm_struct
		    | * v2.6.15-rc1-77-g4557398f8c (Kirill Korotaev) [PATCH] stop_machine() vs. synchronous IPI send deadlock
		    | * v2.6.15-rc1-76-gc5b609797b (Clemens Buchacher) [PATCH] arch/mips/au1000/common/usbdev.c: don'\''t concatenate __FUNCTION__ with strings
		    | * v2.6.15-rc1-75-g8426e1f6af (Nick Piggin) [PATCH] atomic: inc_not_zero
		    | * v2.6.15-rc1-74-g4a6dae6d38 (Nick Piggin) [PATCH] atomic: cmpxchg
		    | * v2.6.15-rc1-73-g53e86b91b7 (Nick Piggin) [PATCH] i386: generic cmpxchg
		    | * v2.6.15-rc1-72-gdbdf65b1b7 (Ingo Molnar) [PATCH] rcutorture: renice to low priority
		    | * v2.6.15-rc1-71-g66341a905e (Paul Mundt) [PATCH] Shut up per_cpu_ptr() on UP
		    | * v2.6.15-rc1-70-g0f5c79f292 (Luiz Fernando Capitulino) [PATCH] Fix sparse warning in proc/task_mmu.c
		    | * v2.6.15-rc1-69-g0ff1b2c8ce (Paul Fulghum) [PATCH] synclink: update to use DMA mapping API
		    | * v2.6.15-rc1-68-gab4eb43ce7 (Denis Lunev) [PATCH] ext3: journal handling on error path in ext3_journalled_writepage()
		    | * v2.6.15-rc1-67-gb17b0421d7 (Heiko Carstens) [PATCH] signal handling: revert sigkill priority fix
		    | * v2.6.15-rc1-66-gba260e23ef (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: fix daemon transport exit path bug
		    | * v2.6.15-rc1-65-g7a590611c0 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: fix access_ok
		    | * v2.6.15-rc1-64-g55c033c1f6 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml console channels: fix the API of console_write
		    | * v2.6.15-rc1-63-gfd9bc53b99 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml console channels: remove console_write wrappers
		    | * v2.6.15-rc1-62-gc50d2c4d66 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: fix mcast network driver error handling
		    | * v2.6.15-rc1-61-g85977376c7 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: fixups for "reuse i386 cpu-specific tuning"
		    | * v2.6.15-rc1-60-g3b8d108a6e (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: micro fixups to arch Kconfig
		    | * v2.6.15-rc1-59-gcbc24afa82 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] uml: remove bogus WARN_ON, triggerable harmlessly on a page fault race
		    | * v2.6.15-rc1-58-g2ab23c95a0 (Paolo '\''Blaisorblade'\'' Giarrusso) [PATCH] Kbuild: index asm-\$(SUBARCH) headers for UML
		    | * v2.6.15-rc1-57-g3b66a1edb0 (Roman Zippel) [PATCH] m68k: convert thread flags to use bit fields
		    | * v2.6.15-rc1-56-gabd03753bd (Al Viro) [PATCH] m68k: m68k-specific thread_info changes
		    | * v2.6.15-rc1-55-gf037360f2e (Al Viro) [PATCH] m68k: thread_info header cleanup
		    | * v2.6.15-rc1-54-g10ebffde3d (Al Viro) [PATCH] m68k: introduce setup_thread_stack() and end_of_stack()
		    | * v2.6.15-rc1-53-ga1261f5461 (Al Viro) [PATCH] m68k: introduce task_thread_info
		    | * v2.6.15-rc1-52-g7feacd5334 (Tim Mann) [PATCH] x86: fix cpu_khz with clock=pit
		    | * v2.6.15-rc1-51-ge27182088e (Jan Beulich) [PATCH] i386: NMI pointer comparison fix
		    | * v2.6.15-rc1-50-g27d99f7ead (Adrian Bunk) [PATCH] arch/i386/mm/init.c: small cleanups
		    | * v2.6.15-rc1-49-g4694ca02d1 (Andrew Morton) [PATCH] powerpc-xmon-build-fix
		    | * v2.6.15-rc1-48-g647422868e (Kumar Gala) [PATCH] ppc32: Add support for handling PCI interrupts on MPC834x PCI expansion card
		    | * v2.6.15-rc1-47-g7fce260a6b (Olof Johansson) [PATCH] ppc: add support for new powerbooks
		    | * v2.6.15-rc1-46-g50c85a19e7 (Christoph Lameter) [PATCH] slab: remove alloc_pages() calls
		    | * v2.6.15-rc1-45-g065d41cb26 (Pekka Enberg) [PATCH] slab: convert cache to page mapping macros
		    | * v2.6.15-rc1-44-g669ed17521 (Nick Piggin) [PATCH] mm: highmem watermarks
		    | * v2.6.15-rc1-43-g2d6c666e87 (Paul Jackson) [PATCH] mm: gfp_noreclaim cleanup
		    | * v2.6.15-rc1-42-g7fb1d9fca5 (Rohit Seth) [PATCH] mm: __alloc_pages cleanup
		    | * v2.6.15-rc1-41-g51c6f666fc (Robin Holt) [PATCH] mm: ZAP_BLOCK causes redundant work
		    | * v2.6.15-rc1-40-g885036d32f (Kirill Korotaev) [PATCH] mm: __GFP_NOFAIL fix
		    | * v2.6.15-rc1-39-gd4d28dd4b1 (Andrew Morton) [PATCH] shpchp_hpc build fix
		    | * v2.6.15-rc1-38-g5d1b8c9ef6 (Andrew Morton) [PATCH] pciehp_hpc build fix
		    | * v2.6.15-rc1-37-gafdd3b3c8e (Richard Purdie) [PATCH] w100fb: platform device conversion fixup
		    | * v2.6.15-rc1-36-gae7642bb05 (Peter Osterlund) [PATCH] packet writing oops fix
		    | * v2.6.15-rc1-35-g5563e77078 (Bob Picco) [PATCH] cpuset: fix return without releasing semaphore
		    | * v2.6.15-rc1-34-g3c8d61bcf2 (Antonino A. Daplas) [PATCH] nvidiafb: Fix bug in nvidiafb_pan_display
		    | * v2.6.15-rc1-33-g89a071b807 (akpm@osdl.org) [PATCH] rpaphp_pci build fix
		    | * v2.6.15-rc1-32-g005f18dfd0 (Christoph Hellwig) [PATCH] fix task_struct leak in ptrace
		    | * v2.6.15-rc1-31-gab76720188 (Antonino A. Daplas) [PATCH] fbdev: fix module dependency loop
		    | * v2.6.15-rc1-30-gc53ca784dc (Andrew Morton) [PATCH] nv_of.c build fix
		    | * v2.6.15-rc1-29-g4c8d3d997e (Kumar Gala) [PATCH] Update email address for Kumar
		    | * v2.6.15-rc1-28-gc1986ee9be (Harald Welte) [PATCH] New Omnikey Cardman 4000 driver
		    | * v2.6.15-rc1-27-g77c44ab1d8 (Harald Welte) [PATCH] New Omnikey Cardman 4040 driver
		    | * v2.6.15-rc1-26-gbca73e4bf8 (Jeff Garzik) [PATCH] move pm_register/etc. to CONFIG_PM_LEGACY, pm_legacy.h
		    | * v2.6.15-rc1-25-g95e861db3e (Eric Dumazet) [PATCH] reorder struct files_struct
		    | * v2.6.15-rc1-24-gd6c7ac081b (Karsten Wiese) [PATCH] x86_64 two timer entries in /sys
		    | * v2.6.15-rc1-23-g47936357c0 (Siddha, Suresh B) [PATCH] x86_64: fix tss limit
		    | * v2.6.15-rc1-22-g4ba529a8a3 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * v2.6.15-rc1-21-g41866a56cc (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/tglx/mtd-2.6
		    | * v2.6.15-rc1-20-gf3a9388e4e (Chris Wright) [PATCH] VFS: local denial-of-service with file leases
		    | * v2.6.15-rc1-19-gdc15ae14e9 (J. Bruce Fields) [PATCH] VFS: Fix memory leak with file leases
		    | * v2.6.15-rc1-18-g9e6c67fd27 (Linus Torvalds) Merge master.kernel.org:/pub/scm/linux/kernel/git/davem/sparc-2.6
		    | * v2.6.15-rc1-17-g8225ccbaf0 (Thomas Graf) [IPV6]: Fix unnecessary GFP_ATOMIC allocation in fib6 dump
		    | * v2.6.15-rc1-16-ga2d7222f0f (Vlad Drukker) [NETFILTER] {ip,nf}_conntrack TCP: Accept SYN+PUSH like SYN
		    | * v2.6.15-rc1-15-gefacfbcb6c (Herbert Xu) [IPV6]: Fix rtnetlink dump infinite loop
		    | * v2.6.15-rc1-14-g4f005551a8 (Dmitry Torokhov) [PATCH] I8K: fix /proc reporting of blank service tags
		    | * v2.6.15-rc1-13-g44e6f84e35 (Prakash Punnoor) [PATCH] fix b2c2 dvb undefined symbol
		    | * v2.6.15-rc1-12-gae5684ceb4 (Linus Torvalds) Merge branch '\''upstream-fixes'\'' of master.kernel.org:/pub/scm/linux/kernel/git/jgarzik/libata-dev
		    | * v2.6.15-rc1-11-g0fde7f5918 (Linus Torvalds) Revert "[PATCH] fbcon: Add rl (Roman Large) font"
		    | * v2.6.15-rc1-10-g3beb207712 (Tejun Heo) [BLOCK] elevator: elv_latter/former_request update
		    | * v2.6.15-rc1-9-g5a7c47eefb (Tejun Heo) [BLOCK] noop-iosched: reimplementation of request dispatching
		    | * v2.6.15-rc1-8-gb740d98f56 (Tejun Heo) [BLOCK] cfq-iosched: fix slice_left calculation
		    | * v2.6.15-rc1-7-gbe56123568 (Tejun Heo) [BLOCK] fix string handling in elv_iosched_store
		    | * v2.6.15-rc1-6-g15853af9f0 (Tejun Heo) [BLOCK] Implement elv_drain_elevator for improved switch error detection
		    | * v2.6.15-rc1-5-g1b5ed5e1f1 (Tejun Heo) [BLOCK] cfq-iosched: cfq forced dispatching fix
		    | * v2.6.15-rc1-4-g407df2aa29 (Tejun Heo) [BLOCK] elevator: run queue in elevator_switch
		    | * v2.6.15-rc1-3-g47a004103d (Jens Axboe) [BLOCK] Document the READ/WRITE splitup of the disk stats
		    | * v2.6.15-rc1-2-gcff3ba2204 (Zachary Amsden) [BLOCK] elevator init fixes #2
		    | * v2.6.15-rc1-1-gb8ea2cb512 (Zachary Amsden) [BLOCK] elevator init fixes
		    |/  
		    * v2.6.15-rc1 (Linus Torvalds) Linux v2.6.15-rc1 (Common Ancestor, Adapted Backport #1 Origin, tag: v2.6.15-rc1)
	EOF

	test_cmp expect.$f out
'

at=18ed1c051317ac
# Regression test for:
# git: merge.c:870: merge_graph: Assertion `!p->flags.topic.update' failed.
test_expect_success LIVE "($live/$at graph=$do_usegraph) Regression 18ed1c051317ac/diagnosis" '
	f=diagnosis &&
	git $usegraph --no-pager show -s --merge-graph=$f $at >out &&
	# debug -d "gdbserver :9997" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	# debug -d "valgrind --leak-check=full --show-leak-kinds=definite,indirect -v" git $usegraph --no-pager show -s --merge-graph=$f $at 5>out &&
	cat >expect.$f<<-EOF &&
		commit 18ed1c051317ac3a685120cead2adb192b802347
		Merge: dab6df6308 36bcbec7ce
		Author: Linus Torvalds <torvalds@woody.osdl.org>
		Date:   Fri Dec 22 18:46:56 2006 -0800

		    Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6
		    
		    * '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6: (68 commits)
		      ACPI: replace kmalloc+memset with kzalloc
		      ACPI: Add support for acpi_load_table/acpi_unload_table_id
		      fbdev: update after backlight argument change
		      ACPI: video: Add dev argument for backlight_device_register
		      ACPI: Implement acpi_video_get_next_level()
		      ACPI: Kconfig - depend on PM rather than selecting it
		      ACPI: fix NULL check in drivers/acpi/osl.c
		      ACPI: make drivers/acpi/ec.c:ec_ecdt static
		      ACPI: prevent processor module from loading on failures
		      ACPI: fix single linked list manipulation
		      ACPI: ibm_acpi: allow clean removal
		      ACPI: fix git automerge failure
		      ACPI: ibm_acpi: respond to workqueue update
		      ACPI: dock: add uevent to indicate change in device status
		      ACPI: ec: Lindent once again
		      ACPI: ec: Change #define to enums there possible.
		      ACPI: ec: Style changes.
		      ACPI: ec: Acquire Global Lock under EC mutex.
		      ACPI: ec: Drop udelay() from poll mode. Loop by reading status field instead.
		      ACPI: ec: Rename gpe_bit to gpe
		      ...

		Merge graph:
		    *   v2.6.20-rc1-124-g18ed1c0513 (Linus Torvalds) Merge branch '\''release'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/lenb/linux-acpi-2.6 (This Commit)
		    |\  
		    | * v2.6.20-rc1-16-g36bcbec7ce (Burman Yan) ACPI: replace kmalloc+memset with kzalloc (Branch)
		    | *   v2.6.20-rc1-15-g5b7b411955 (Len Brown) Pull sgi into test branch (Adapted Backport #2 Merge)
		    | |\  
		    | | * 0f0fe1a08a (John Keller) ACPI: Add support for acpi_load_table/acpi_unload_table_id
		    | * | v2.6.20-rc1-14-g9774f33841 (Len Brown) merge linus into test branch (Trivial Backport #1 Merge)
		    | |\| 
		    | * |   v2.6.20-rc1-13-g3be11c8f4f (Len Brown) Pull bugfix into test branch (Final Topic #7 V2 Merge)
		    | |\ \  
		    | | * | 6796a1204c (Andrew Morton) ACPI: Kconfig - depend on PM rather than selecting it (Topic #7 V2)
		    | * | |   v2.6.20-rc1-12-g706b75ddbe (Len Brown) Pull ec into test branch (Final Topic #6 V2 Merge)
		    | |\ \ \  
		    | | * | | a854e08a5a (Adrian Bunk) ACPI: make drivers/acpi/ec.c:ec_ecdt static (Topic #6 V2)
		    | * | | |   v2.6.20-rc1-11-g40b20c257a (Len Brown) Pull platform-drivers into test branch (Final Topic #5 V2 Merge)
		    | |\ \ \ \  
		    | | * | | | a8274d57af (James Simmons) fbdev: update after backlight argument change (Topic #5 V2)
		    | * | | | |   v2.6.20-rc1-10-gcece901481 (Len Brown) Pull style into test branch (Add Topic #4)
		    | |\ \ \ \ \  
		    | | * | | | | 50dd096973 (Jan Engelhardt) ACPI: Remove unnecessary from/to-void* and to-void casts in drivers/acpi (Topic #4)
		    | |  / / / /  
		    | * | | | |   v2.6.20-rc1-9-gcfee47f99b (Len Brown) Pull bugfix into test branch (Initial Topic #7 V1 Merge)
		    | |\ \ \ \ \  
		    | | | |_|/ /  
		    | | |/| | |   
		    | | * | | | 9185cfa925 (Rafael J. Wysocki) ACPI: S4: Use "platform" rather than "shutdown" mode by default (Topic #7 V1)
		    | |  / / /  
		    | * | | |   v2.6.20-rc1-7-g463e7c7cf9 (Len Brown) Pull trivial into test branch (Add Topic #3)
		    | |\ \ \ \  
		    | | * | | | 7d63c67591 (Henrique de Moraes Holschuh) ACPI: ibm-acpi: new ibm-acpi maintainer (Topic #3)
		    | |  / / /  
		    | * | | | v2.6.20-rc1-5-g6bfe5c9d6f (Len Brown) Pull platform-drivers into test branch (Initial Topic #5 V1 Merge)
		    | |\| | | 
		    | | * | | f9ff43a626 (Henrique de Moraes Holschuh) ACPI: ibm-acpi: update version and copyright (Topic #5 V1)
		    | |  / /  
		    | * | |   v2.6.20-rc1-4-gb361735043 (Len Brown) Pull button into test branch (Add Topic #2)
		    | |\ \ \  
		    | | * | | c0968f0ea2 (Dmitry Torokhov) ACPI: button: register with input layer (Topic #2)
		    | |  / /  
		    | * | |   v2.6.20-rc1-3-gfb7665544d (Len Brown) Pull dock into test branch (Add Topic #1)
		    | |\ \ \  
		    | | * | | 8ea86e0ba7 (Kristen Carlson Accardi) ACPI: dock: add uevent to indicate change in device status (Topic #1)
		    | |  / /  
		    | * | | v2.6.20-rc1-2-g678f2b7df2 (Len Brown) Pull ec into test branch (Initial Topic #6 V1 Merge)
		    | |\| | 
		    | | * | 6ccedb10e3 (Alexey Starikovskiy) ACPI: ec: Lindent once again (Topic #6 V1)
		    | |  /  
		    * | / v2.6.20-rc1-123-gdab6df6308 (Marcel Holtmann) [PATCH] Call init_timer() for ISDN PPP CCP reset state timer (Merge Head)
		    | |/  
		    |/|   
		    * | v2.6.20-rc1-42-gf238085415 (Linus Torvalds) Merge branch '\''for-linus'\'' of git://git.kernel.org/pub/scm/linux/kernel/git/jikos/hid (Adapted Backport #2 Origin, Trivial Backport #1 Origin)
		    |/  
		    * v2.6.20-rc1-1-gd1998ef38a (Ben Collins) [PATCH] ib_verbs: Use explicit if-else statements to avoid errors with do-while macros (Common Ancestor)
	EOF

	test_cmp expect.$f out
'
done
cd ..
if test_have_prereq SANDBOX ; then
		test_unset_prereq SANDBOX
		test_set_prereq LIVE
fi
done
fi
test_done
