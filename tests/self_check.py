#!/usr/bin/env python3
import subprocess


def main():
    subprocess.check_call(["cmake", "-S", ".", "-B", "build"])
    subprocess.check_call(["cmake", "--build", "build"])
    subprocess.check_call(["./poc-server", "--self-check"])


if __name__ == "__main__":
    main()
