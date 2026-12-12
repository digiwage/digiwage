# Recover an encrypted HD wallet backup

Restore the encrypted wallet file with Core stopped, then start Core and let it
finish synchronizing with the chain. Core can recognize payments to keys already
in the backup while the wallet is locked. For encrypted HD wallets,
`getwalletinfo` reports `hd_recovery_pending` when historical key discovery still
needs a fully unlocked wallet. The pending block locator survives restarts.

Unlock the wallet with its correct passphrase using `walletpassphrase`, with
`stakingonly` set to `false` and a finite timeout appropriate for the scan.
Supply the passphrase through your authenticated local RPC client. While that
unlock is active, call `recoverhdwallet` before issuing new receiving or change
addresses from the restored wallet.

A result with `complete: true` means the saved range was scanned and replayed.
Check the recovered transactions and balance, then call `walletlock` if you are
finished before the wallet relocks automatically. When the pending flag is clear,
a subsequent default recovery call returns immediately without rereading blocks.

An older Core version may already have advanced the normal rescan locator
without saving a pending one. Call `recoverhdwallet true` to start at genesis in
that case. The scan requires the corresponding block data locally.

A call derives at most 10,000 new keys. You can pass a lower limit as the
second argument, for example `recoverhdwallet false 1000`. If a call returns
`complete: false`, the scan is still pending. Finish syncing if necessary,
unlock again if the wallet has relocked, and call `recoverhdwallet` without
the genesis argument to resume using the stored locator and derived public
keys. The requested unlock timeout continues to apply during recovery. The
staking-only unlock mode cannot authorize this RPC.

## Discovery limits

The scan follows the wallet's configured keypool lookahead. Payments beyond
that window become discoverable when a confirmed payment within the reserve
pool advances the window. A gap with no such anchor can hide later payments.
If you know the gap and can afford a larger keypool, configure a suitable
`-keypool` size before recovery and repeat from genesis if the earlier scan
already completed. Check the transaction inventory against your own records.

Recovery reconstructs transactions and derived keys from available blocks.
Wallet labels and other metadata created after the backup can only be
recovered from another wallet backup.
