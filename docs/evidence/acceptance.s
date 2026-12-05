	.file	"cminor"
	.text
	.globl	square                          # -- Begin function square
	.p2align	4
	.type	square,@function
square:                                 # @square
	.cfi_startproc
# %bb.0:                                # %entry
	movl	%edi, -4(%rsp)
	movl	-4(%rsp), %eax
	imull	-4(%rsp), %eax
	retq
.Lfunc_end0:
	.size	square, .Lfunc_end0-square
	.cfi_endproc
                                        # -- End function
	.globl	main                            # -- Begin function main
	.p2align	4
	.type	main,@function
main:                                   # @main
	.cfi_startproc
# %bb.0:                                # %entry
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	xorl	%eax, %eax
	addl	$0, %eax
	movl	%eax, 20(%rsp)
	movl	$1, %eax
	addl	$0, %eax
	movl	%eax, 16(%rsp)
.LBB1_1:                                # %L0
                                        # =>This Inner Loop Header: Depth=1
	movl	16(%rsp), %eax
	movl	$5, %ecx
	addl	$0, %ecx
	cmpl	%ecx, %eax
	setle	%al
	andb	$1, %al
	movzbl	%al, %eax
	cmpl	$0, %eax
	je	.LBB1_3
# %bb.2:                                # %L1
                                        #   in Loop: Header=BB1_1 Depth=1
	movl	20(%rsp), %eax
	movl	%eax, 12(%rsp)                  # 4-byte Spill
	movl	16(%rsp), %edi
	callq	square@PLT
	movl	%eax, %ecx
	movl	12(%rsp), %eax                  # 4-byte Reload
	addl	%ecx, %eax
	movl	%eax, 20(%rsp)
	movl	16(%rsp), %eax
	movl	$1, %ecx
	addl	$0, %ecx
	addl	%ecx, %eax
	movl	%eax, 16(%rsp)
	jmp	.LBB1_1
.LBB1_3:                                # %L2
	movl	20(%rsp), %eax
	movl	$55, %ecx
	addl	$0, %ecx
	cmpl	%ecx, %eax
	setne	%al
	andb	$1, %al
	movzbl	%al, %eax
	cmpl	$0, %eax
	je	.LBB1_5
# %bb.4:                                # %L3
	movl	$1, %eax
	addl	$0, %eax
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB1_5:                                # %L4
	.cfi_def_cfa_offset 32
	xorl	%eax, %eax
	addl	$0, %eax
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end1:
	.size	main, .Lfunc_end1-main
	.cfi_endproc
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
