# nux.rb — Homebrew formula for Nux_Lang
#
# Install from source:
#   brew install ./packaging/nux.rb
#
# Deterministic build: the formula runs build.sh with a fixed profile
# (hermetic preset), so the resulting binaries are reproducible.
class Nux < Formula
  desc "Rust-style systems language: memory safety + assembly-level speed"
  homepage "https://github.com/DoguparthiAakash/Nux_Lang"
  url "https://github.com/DoguparthiAakash/Nux_Lang.git", branch: "main"
  version "0.6.0"

  depends_on "make" => :build

  def install
    system "./build.sh", "--preset=hermetic"
    bin.install "build/nuxc"
    bin.install "build/nux" if File.exist?("build/nux")
    (lib/"nux/std").mkpath
    cp_r Dir["lib/*"], lib/"nux/std"
    doc.install Dir["docs/*"] if Dir.exist?("docs")
  end

  test do
    assert_match version.to_s, shell_output("#{bin}/nuxc --version")
  end
end
