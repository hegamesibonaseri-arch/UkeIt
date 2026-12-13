# Termux Git & GitHub Setup Guide for UkeIt

## 1. Update Termux & Install Git
```bash
pkg update && pkg upgrade -y
pkg install git unzip zip -y
termux-setup-storage
```

## 2. Extract into Termux Home (`~/UkeIt`)
```bash
mkdir -p ~/UkeIt
cd ~/UkeIt
unzip ~/storage/downloads/UkeIt-CI-and-Upgrade-Kit.zip -d ~/UkeIt
```
Copy your `index.html`, `CMakeLists.txt`, and `Source/` folder into `~/UkeIt`.

## 3. Configure Git Identity
```bash
git config --global user.name "Your Name"
git config --global user.email "your-email@example.com"
```

## 4. Commit & Push to GitHub
```bash
git init
git branch -M main
git add .
git commit -m "Commit 1: UkeIt baseline Web Studio, C++17 JUCE plugin, and CI workflows"
git remote add origin https://github.com/YOUR_USERNAME/UkeIt.git
git push -u origin main
```
Use a GitHub Personal Access Token (Classic) with `repo` and `workflow` scopes when prompted for your password.

## 5. Zip Your Local Repo in Termux Anytime
```bash
cd ~
zip -r ~/storage/downloads/UkeIt-Full-Repo.zip UkeIt -x "UkeIt/.git/*" "UkeIt/build/*"
```
