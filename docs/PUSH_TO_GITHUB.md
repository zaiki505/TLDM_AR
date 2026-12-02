# How to push this project to GitHub

Repository: https://github.com/zaiki505/TLDM-AR-app

The repository already has one commit, made when it was created on GitHub. It holds only a short `README.md`. Your local project has no Git history yet. The steps below connect the two and replace that README with the full one.

Run every command in **Git Bash** or **PowerShell**, from the project folder:

```bash
cd C:/Users/Kekes/Downloads/TLDM_AR
```

---

## 1. One-time tools

1. Install Git: https://git-scm.com/download/win. Accept the defaults.
2. Install Git LFS (large file storage). It ships with Git for Windows. Turn it on once:
   ```bash
   git lfs install
   ```
3. Tell Git who you are, if you have not done this before:
   ```bash
   git config --global user.name "Your Name"
   git config --global user.email "you@example.com"
   ```
   Use the email linked to your GitHub account so the commits show your avatar.

## 2. Close Unreal and Visual Studio

Close both before the first commit. They lock files in `Intermediate` and `Saved`. Those folders are in `.gitignore`, so they are not uploaded anyway.

## 3. Create the local repository

```bash
git init -b main
git remote add origin https://github.com/zaiki505/TLDM-AR-app.git
```

## 4. Check what will be uploaded

```bash
git add .
git status
```

You should see `Config/`, `Content/`, `Source/`, `Build/Android/res/`, `docs/`, `README.md`, `.gitignore`, `.gitattributes` and `TLDM_AR.uproject`.

You should **not** see `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/` or any `.sln` file. If one appears, check that `.gitignore` is in the project root, then run `git rm -r --cached <folder>`.

Check that the map goes through LFS:

```bash
git lfs ls-files
```

`Content/Maps/L_Main.umap` should be listed.

## 5. Commit

```bash
git commit -m "TLDM AR v1.1.0: Unreal Engine 5.8 AR museum app"
```

## 6. Join the existing GitHub history and push

The GitHub repository already has a commit that your local repository does not know about. Git refuses to push until the two histories are joined. Pick one option.

**Option A: keep the GitHub commit (recommended).** It merges the two histories and keeps everything.

```bash
git pull origin main --allow-unrelated-histories
```

Git reports a conflict in `README.md`, because both sides created it. Keep your local version:

```bash
git checkout --ours README.md
git add README.md
git commit -m "Merge initial GitHub commit"
git push -u origin main
```

**Option B: replace the GitHub commit.** Use this only if nobody else has pushed to the repository yet. It overwrites the remote history.

```bash
git push -u origin main --force
```

When Git asks you to sign in, a browser window opens. Sign in to GitHub and approve. If you are asked for a password in the terminal, use a personal access token from **GitHub > Settings > Developer settings > Personal access tokens**, not your account password.

## 7. Set up the repository page

On https://github.com/zaiki505/TLDM-AR-app, click the gear icon next to **About** on the right side:

- **Description:** `AR mobile guide for the Royal Malaysian Navy Museum. Unreal Engine 5.8 + ARCore. BITM3113, JEVENGERS.`
- **Topics:** `unreal-engine`, `augmented-reality`, `arcore`, `android`, `museum`, `cpp`, `utem`
- Untick **Packages** and **Deployments** if you do not use them.

Optional:
- **Settings > General > Features:** turn on **Issues** to track bugs with the team.
- **Settings > Branches:** add a rule for `main` that requires a pull request before merging. This matches the Git ground rules in the proposal.
- **Settings > Collaborators:** invite the other four members.

## 8. Daily work after the first push

```bash
git pull                      # get the team's latest work first
git checkout -b feature/short-name
# ...edit, build, test...
git add .
git commit -m "Describe what changed"
git push -u origin feature/short-name
```

Then open a pull request on GitHub, ask one teammate to review, and merge it into `main`.

## 9. Common problems

| Message | Fix |
|---|---|
| `rejected ... fetch first` | The remote has commits you do not have. Run `git pull` (or step 6, Option A, the first time). |
| `refusing to merge unrelated histories` | Add `--allow-unrelated-histories` to the pull, as in step 6. |
| `This exceeds GitHub's file size limit of 100 MB` | A large file is not tracked by LFS. Add its extension to `.gitattributes` with `git lfs track "*.ext"`, then `git rm --cached <file>`, `git add <file>` and commit again. |
| The map is a tiny text file after cloning | Git LFS was not installed when cloning. Run `git lfs install` and then `git lfs pull`. |
