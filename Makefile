GO ?= go
RUBY ?= ruby
PYTHON ?= python3

.PHONY: test test-ruby test-go verify bench-go

test: test-ruby test-go verify

test-ruby:
	$(RUBY) ruby/test/laminar_sort_test.rb
	$(RUBY) ruby/bin/demo.rb

test-go:
	cd go && $(GO) vet ./... && $(GO) test -race -v -run '^Test' ./...

verify:
	$(PYTHON) verify/verify_networks.py
	$(PYTHON) verify/verify_spec.py docs/spec.md

bench-go:
	cd go && $(GO) test -run '^$$' -bench=. -benchmem -count=3 ./...
