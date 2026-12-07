// SPDX-License-Identifier: Apache-2.0
pragma solidity ^0.8.0;
contract NqonlValidator {
    function validateLine(bytes memory s) public pure returns (bool) {
        bool hasEq = false;
        for (uint256 i = 0; i < s.length; i++) {
            if (s[i] == 0x3d) hasEq = true;
        }
        return s.length > 0 && hasEq;
    }
}
