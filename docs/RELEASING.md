# Release erstellen und signieren

## Einmalig einrichten

1. **Repository öffentlich machen:** GitHub → Settings → General → Danger Zone → *Change visibility* → Public.
2. **Zwei-Faktor-Anmeldung** für dein GitHub-Konto einschalten (Settings → Password and authentication). SignPath verlangt sie.
3. **Erstes Release ohne Signatur:** einen Tag pushen (siehe unten). SignPath signiert nur Software, die schon veröffentlicht ist.
4. **Bei SignPath Foundation bewerben:** https://signpath.org/apply. Angaben: Repository-URL, Lizenz AGPL-3.0,
   Code signing policy (`CODE_SIGNING_POLICY.md`), Build über GitHub Actions.
5. Nach der Zusage im SignPath-Portal:
   - Projekt mit Slug `drONE` anlegen und mit diesem GitHub-Repository verknüpfen (Trusted Build System: GitHub.com).
   - Zwei *Artifact configurations* anlegen: Slug `plugins` mit dem Inhalt von `.signpath/artifact-configurations/plugins.xml`
     und Slug `installer` mit `.signpath/artifact-configurations/installer.xml`.
   - Signing policy `release-signing` mit dir als Approver.
   - Einen API-Token (CI User, Rolle Submitter) erzeugen.
6. In GitHub unter Settings → Secrets and variables → Actions:
   - Secret `SIGNPATH_API_TOKEN` = der API-Token
   - Variable `SIGNPATH_ORGANIZATION_ID` = deine Organisations-ID aus der SignPath-URL
   - nur falls anders benannt: Variablen `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_POLICY_SLUG`

## Jede neue Version

1. Version in `CMakeLists.txt` erhöhen (`project(drONE VERSION …)`). Installer-Namen und Dateiinfos übernehmen sie automatisch.
2. Tag setzen und pushen:
   ```bash
   git tag v1.1.1
   git push origin v1.1.1
   ```
3. Der Workflow baut alles. Ist SignPath eingerichtet, erscheint im SignPath-Portal eine Signieranfrage: zweimal **Approve**
   (erst Plugins, dann Installer).
4. Die Installer hängen danach automatisch am GitHub-Release `v1.1.1`.
