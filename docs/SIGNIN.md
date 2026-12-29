# Microsoft sign-in setup

## 🔐 Microsoft sign-in setup

> [!IMPORTANT]
> Microsoft sign-in doesn't work at the moment. **Play** starts online when a saved Microsoft account is present; otherwise it uses the local offline profile. The setup instructions below are kept for when sign-in works again.

Online Play uses Microsoft's device-code flow. The console shows a web address and code (plus a scannable QR code on the waiting screen); open the address on your phone or PC and enter the code to approve sign-in. To sign in, create a public-client app registration in Microsoft Entra ID:

1. Open <https://portal.azure.com> → **Microsoft Entra ID → App registrations → New registration**.
2. Choose **Accounts in any organizational directory and personal Microsoft accounts**, leave **Redirect URI** empty, and select **Register**.
3. Copy the **Application (client) ID**.
4. Open **Authentication**, enable **Allow public client flows**, and select **Save**.
5. Upload `settings.cfg` to the console:

   ```sh
   printf 'client_id=%s\n' '<YOUR-CLIENT-ID>' > /tmp/settings.cfg
   curl -T /tmp/settings.cfg ftp://<PS4_IP>:2121/data/tessel/
   ```

> [!IMPORTANT]
> Keep `client_id` on the console and out of this repository. Microsoft sign-in doesn't work at the moment; these steps are kept for when it works again.

Tessel refreshes saved Microsoft tokens automatically on a monotonic deadline, keeps the account through temporary network failures, and clears it only when Microsoft rejects the refresh (`invalid_grant`).
