[← Back to the README](../README.md)

# Mail

The board can show how many unread messages wait in up to five mailboxes, who wrote and about what. It reads the mailboxes itself and only looks: messages stay unread.

## 1. Get an app password

An app password is a second password that you make for one device only. Your real password keeps working and is never entered on the board. Make it before you open the settings, because the settings page has no internet.

| Mailbox | What you need |
|---|---|
| Gmail | an [app password](https://support.google.com/accounts/answer/185833), after turning on 2-Step Verification |
| iCloud | an [app-specific password](https://support.apple.com/102654) |
| Another one with IMAP, such as Fastmail or GMX | usually an app password from its security settings, for some also the name of the mail server |
| Outlook.com, Hotmail | not possible: Microsoft has [stopped accepting passwords](https://support.microsoft.com/office/c5d65390-9676-4763-b41f-d7986499a90d). Try Home Assistant. |
| Proton Mail | only with [Proton Bridge](https://proton.me/mail/bridge), which needs a paid plan and a computer, so not directly |

> [!IMPORTANT]
> An app password opens the whole mailbox, not only the subjects. Read [how it is stored](security.md#what-the-board-stores). You can revoke it at any time where you made it.

## 2. Add the mailbox

1. Hold the button on the board for 3 seconds, choose **Settings** and scan the QR code with a phone.
2. Open **Mail**, press **Add a mailbox**, enter the address and the app password. For the common services the board knows the mail server.
3. Press **Save and restart**. The screen says once that mail works and how many messages are unread.

A mailbox with nothing unread takes no place on the screen.

## Good to know

- If others can see your desk, switch off **Show senders and subjects**. Only the numbers remain.
- For Gmail there is a switch that leaves out promotions and social mail.
- [Home Assistant](home-assistant.md) can count the mail instead. Use one way for each mailbox, or it is counted twice.
