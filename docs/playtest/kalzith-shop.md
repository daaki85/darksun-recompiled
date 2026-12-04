# Kalzith’s shop on Shattered Lands

With Daaki’s slot 1 save, selecting “Show us what you have” ended the Linux program with “Stack overflow!” (exit 87) on both the released 0.1.3 / 2.20.4 pair and the held #76 / mod #578 pair. The reported Windows exit was 101. The Linux trace identified an instruction decoding error in the shop price formatter. It did not record a failed DOS allocation.

The mod patch computes a stack price and invokes INT 98h halfway through the replacement bytes. Recompiled used to decode the following site number as the first byte of a two-byte instruction. The helper returned one byte later, between those instruction boundaries. Accounting for the site number resumes at the short jump after it.

| Linux run | Largest free DOS block before opening | Shop |
| --- | ---: | --- |
| Released build | 64,528 bytes | Exit 87 |
| Held build with additional return entries alone | 60,096 bytes | Exit 87 |
| Held build with corrected decoding | 60,096 bytes | Opened, 89,792 bytes free in one block |

![Gerakis looking at Kalzith’s stock in Recompiled after choosing to trade](kalzith-shop.png)
