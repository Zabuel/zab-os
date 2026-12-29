# Ouvre le port du serveur de l'assistant aux appareils du reseau local (lance par setup.py, en administrateur)
foreach ($protocol in 'TCP', 'UDP') {
    New-NetFirewallRule -DisplayName "Assistant Cardputer ($protocol)" -Direction Inbound -Action Allow `
        -Protocol $protocol -LocalPort 8737 -Profile Private -RemoteAddress LocalSubnet | Out-Null
}
