/**
 * Sign verify message utilities.
 */
#ifndef BITCOIN_UTIL_SIGNSTR_H
#define BITCOIN_UTIL_SIGNSTR_H

#include <string>
#include <key.h>
#include <hash.h>


namespace SignStr
{
const std::string strMessageMagic = "DigiWage Signed Message:\n";

// The functions below sign and verify proofs of delegation (PoD). Pass the
// network's Consensus::Params::podMessageMagic: the delegations contract
// verifies the same prefix.

inline bool SignMessage(const CKey& key, const std::string& strMessage, std::vector<unsigned char>& vchSig, const std::string& magic)
{
    CHashWriter ss(SER_GETHASH, 0);
    ss << magic;
    ss << strMessage;

    return key.SignCompact(ss.GetHash(), vchSig);
}

inline bool VerifyMessage(const CKeyID& keyID, const std::string& strMessage, const std::vector<unsigned char>& vchSig, const std::string& magic)
{
    CHashWriter ss(SER_GETHASH, 0);
    ss << magic;
    ss << strMessage;

    CPubKey pubkey;
    if (!pubkey.RecoverCompact(ss.GetHash(), vchSig))
        return false;

    return (pubkey.GetID() == keyID);
}

inline bool GetKeyIdMessage(const std::string& strMessage, const std::vector<unsigned char>& vchSig, CKeyID& keyID, const std::string& magic)
{
    CHashWriter ss(SER_GETHASH, 0);
    ss << magic;
    ss << strMessage;

    CPubKey pubkey;
    if (!pubkey.RecoverCompact(ss.GetHash(), vchSig))
        return false;

    keyID = pubkey.GetID();
    return true;
}
}

#endif // BITCOIN_UTIL_SIGNSTR_H
